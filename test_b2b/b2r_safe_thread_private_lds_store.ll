; Provably thread-private static LDS array (indexed exclusively by workitem.id.x())
; with a live loop-header PHI carrying the last accessed value may use branchless
; select+store RMW with zero redundant load.
; Conversely, a static LDS array accessed with cross-lane indexing (tid ^ 1)
; must NEVER be rewritten into an unguarded RMW.

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

@priv_lds = internal addrspace(3) global [64 x [10 x i32]] undef, align 16
@shared_lds = internal addrspace(3) global [64 x [10 x i32]] undef, align 16

declare i32 @llvm.amdgcn.workitem.id.x() #0

; CHECK-LABEL: define amdgpu_kernel void @test_thread_private_lds_live_fwd(
; CHECK-NOT: predication.split
; CHECK-NOT: rr.redun.load
; CHECK: %[[SEL:[a-zA-Z0-9._]+]] = select i1 %[[COND:[a-zA-Z0-9._]+]], i32 %[[OLD:[a-zA-Z0-9._]+]], i32 %[[NEW:[a-zA-Z0-9._]+]]
; CHECK-NEXT: store i32 %[[SEL]], i32 addrspace(3)* %[[PTR:[a-zA-Z0-9._]+]], align 4
define amdgpu_kernel void @test_thread_private_lds_live_fwd(i32 %init, i32 %mask, i32 %limit, i32 addrspace(1)* %out) #1 {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %p0 = getelementptr inbounds [64 x [10 x i32]], [64 x [10 x i32]] addrspace(3)* @priv_lds, i32 0, i32 %tid, i32 0
  store i32 %init, i32 addrspace(3)* %p0, align 4
  br label %loop

loop:
  %cur = phi i32 [ %init, %entry ], [ %next_val, %latch ]
  %acc = phi i32 [ 0, %entry ], [ %acc_next, %latch ]
  %idx = phi i32 [ 0, %entry ], [ %idx_next, %latch ]
  %andv = and i32 %cur, %mask
  %done_lvl = icmp eq i32 %andv, %mask
  br i1 %done_lvl, label %arm_back, label %arm_step

arm_back:
  %dec = add nsw i32 %idx, -1
  br label %merge

arm_step:
  %ps = getelementptr inbounds [64 x [10 x i32]], [64 x [10 x i32]] addrspace(3)* @priv_lds, i32 0, i32 %tid, i32 %idx
  %p1 = add i32 %cur, 1
  %nv = or i32 %p1, %cur
  store i32 %nv, i32 addrspace(3)* %ps, align 4
  %inc = add nuw nsw i32 %idx, 1
  %hit = icmp eq i32 %inc, %limit
  br i1 %hit, label %arm_sol, label %arm_cont

arm_sol:
  %acc_sol = add nsw i32 %acc, 1
  %dec_sol = add nsw i32 %idx, -1
  br label %merge

arm_cont:
  br label %merge

merge:
  %idx_next = phi i32 [ %dec, %arm_back ], [ %dec_sol, %arm_sol ], [ %inc, %arm_cont ]
  %acc_next = phi i32 [ %acc, %arm_back ], [ %acc_sol, %arm_sol ], [ %acc, %arm_cont ]
  %keep = icmp sgt i32 %idx_next, -1
  br i1 %keep, label %latch, label %exit

latch:
  %pl = getelementptr inbounds [64 x [10 x i32]], [64 x [10 x i32]] addrspace(3)* @priv_lds, i32 0, i32 %tid, i32 %idx_next
  %next_val = load i32, i32 addrspace(3)* %pl, align 4
  br label %loop

exit:
  %po = getelementptr inbounds i32, i32 addrspace(1)* %out, i32 %tid
  store i32 %acc_next, i32 addrspace(1)* %po, align 4
  ret void
}

; Cross-lane LDS access (tid ^ 1): must NOT do unguarded branchless RMW.
; CHECK-LABEL: define amdgpu_kernel void @test_cross_lane_lds_no_rmw(
; CHECK-NOT: rr.redun.load
; CHECK-NOT: rr.store.sel
; CHECK: br i1 %done_lvl, label %predication.tail, label %predication.split
; CHECK: predication.split:
; CHECK-NEXT: store i32
define amdgpu_kernel void @test_cross_lane_lds_no_rmw(i32 %init, i32 %mask, i32 %limit, i32 addrspace(1)* %out) #1 {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %peer = xor i32 %tid, 1
  %p0 = getelementptr inbounds [64 x [10 x i32]], [64 x [10 x i32]] addrspace(3)* @shared_lds, i32 0, i32 %tid, i32 0
  store i32 %init, i32 addrspace(3)* %p0, align 4
  br label %loop

loop:
  %cur = phi i32 [ %init, %entry ], [ %next_val, %latch ]
  %acc = phi i32 [ 0, %entry ], [ %acc_next, %latch ]
  %idx = phi i32 [ 0, %entry ], [ %idx_next, %latch ]
  %andv = and i32 %cur, %mask
  %done_lvl = icmp eq i32 %andv, %mask
  br i1 %done_lvl, label %arm_back, label %arm_step

arm_back:
  %dec = add nsw i32 %idx, -1
  br label %merge

arm_step:
  %ps = getelementptr inbounds [64 x [10 x i32]], [64 x [10 x i32]] addrspace(3)* @shared_lds, i32 0, i32 %tid, i32 %idx
  %p1 = add i32 %cur, 1
  %nv = or i32 %p1, %cur
  store i32 %nv, i32 addrspace(3)* %ps, align 4
  %inc = add nuw nsw i32 %idx, 1
  %hit = icmp eq i32 %inc, %limit
  br i1 %hit, label %arm_sol, label %arm_cont

arm_sol:
  %acc_sol = add nsw i32 %acc, 1
  %dec_sol = add nsw i32 %idx, -1
  br label %merge

arm_cont:
  br label %merge

merge:
  %idx_next = phi i32 [ %dec, %arm_back ], [ %dec_sol, %arm_sol ], [ %inc, %arm_cont ]
  %acc_next = phi i32 [ %acc, %arm_back ], [ %acc_sol, %arm_sol ], [ %acc, %arm_cont ]
  %keep = icmp sgt i32 %idx_next, -1
  br i1 %keep, label %latch, label %exit

latch:
  %pl = getelementptr inbounds [64 x [10 x i32]], [64 x [10 x i32]] addrspace(3)* @shared_lds, i32 0, i32 %peer, i32 %idx_next
  %next_val = load i32, i32 addrspace(3)* %pl, align 4
  br label %loop

exit:
  %po = getelementptr inbounds i32, i32 addrspace(1)* %out, i32 %tid
  store i32 %acc_next, i32 addrspace(1)* %po, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
attributes #1 = { "target-cpu"="gfx906" }
