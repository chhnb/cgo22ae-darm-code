; RUN: opt -load-pass-plugin=%plugin -passes="cfmelder,verify" -darm-pre-canonicalize=false -darm-cost-mode=cycles -darm-target-profile=gfx1100 -S %s | FileCheck %s

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-p7:160:256:256:32-p8:128:128:128:48-p9:192:256:256:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7:8:9"
target triple = "amdgcn-amd-amdhsa"

@priv_lds = internal unnamed_addr addrspace(3) global [64 x [10 x i32]] undef, align 16
@shared_lds = internal unnamed_addr addrspace(3) global [64 x i32] undef, align 16

declare i32 @llvm.amdgcn.workitem.id.x() #0

; Positive case: LLVM 22 opaque-pointer chained row/cell GEP on thread-private
; static LDS indexed strictly by workitem.id.x(), with dominating load of the
; exact pointer in DivBB -> branchless predicated RMW with live-value forwarding
; (no rr.redun.load, no predication.split).
; CHECK-LABEL: define amdgpu_kernel void @safe_opaque_thread_private_lds(
; CHECK-NOT: rr.redun.load
; CHECK-NOT: predication.split
; CHECK: select i1
; CHECK: store i32
; CHECK: ret void
define amdgpu_kernel void @safe_opaque_thread_private_lds(i32 %k, ptr addrspace(1) %out) #1 {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %row = getelementptr inbounds nuw [10 x i32], ptr addrspace(3) @priv_lds, i32 %tid
  store i32 %k, ptr addrspace(3) %row, align 4
  br label %loop

loop:
  %idx = phi i32 [ 0, %entry ], [ %next, %latch ]
  %cell = getelementptr inbounds nuw i32, ptr addrspace(3) %row, i32 %idx
  %old = load i32, ptr addrspace(3) %cell, align 4
  %cond0 = icmp eq i32 %old, 0
  br i1 %cond0, label %left, label %right

left:
  %dec0 = add nsw i32 %idx, -1
  br label %latch

right:
  %upd = add i32 %old, 1
  store i32 %upd, ptr addrspace(3) %cell, align 4
  %cond1 = icmp eq i32 %upd, 7
  br i1 %cond1, label %r_hit, label %r_miss

r_hit:
  %dec1 = add nsw i32 %idx, -1
  br label %latch

r_miss:
  %inc1 = add nuw nsw i32 %idx, 1
  br label %latch

latch:
  %next = phi i32 [ %dec0, %left ], [ %dec1, %r_hit ], [ %inc1, %r_miss ]
  %cont = icmp sgt i32 %next, -1
  br i1 %cont, label %loop, label %exit

exit:
  %pout = getelementptr inbounds i32, ptr addrspace(1) %out, i32 %tid
  store i32 %next, ptr addrspace(1) %pout, align 4
  ret void
}

; Negative case: cross-thread byte-offset GEP on @shared_lds -> NOT thread-private;
; must NOT emit unguarded rr.redun.load / rr.store.sel on @shared_lds.
; CHECK-LABEL: define amdgpu_kernel void @unsafe_cross_thread_lds(
; CHECK-NOT: rr.redun.load
; CHECK-NOT: rr.store.sel
; CHECK: ret void
define amdgpu_kernel void @unsafe_cross_thread_lds(i32 %k, ptr addrspace(1) %out) #1 {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %p0 = getelementptr inbounds nuw i32, ptr addrspace(3) @shared_lds, i32 %tid
  %p_peer = getelementptr inbounds nuw i8, ptr addrspace(3) %p0, i32 128
  %v0 = load i32, ptr addrspace(3) %p0, align 4
  %v1 = load i32, ptr addrspace(3) %p_peer, align 4
  %cond0 = icmp eq i32 %v0, 0
  br i1 %cond0, label %left, label %right

left:
  %a0 = add i32 %k, -1
  br label %join

right:
  %s = add i32 %v0, %v1
  store i32 %s, ptr addrspace(3) %p0, align 4
  %cond1 = icmp eq i32 %s, 7
  br i1 %cond1, label %r_hit, label %r_miss

r_hit:
  %a1 = add i32 %k, -1
  br label %join

r_miss:
  %a2 = add i32 %k, 1
  br label %join

join:
  %res = phi i32 [ %a0, %left ], [ %a1, %r_hit ], [ %a2, %r_miss ]
  %pout = getelementptr inbounds i32, ptr addrspace(1) %out, i32 %tid
  store i32 %res, ptr addrspace(1) %pout, align 4
  ret void
}

attributes #0 = { nounwind speculatable willreturn memory(none) }
attributes #1 = { "target-cpu"="gfx1100" }
