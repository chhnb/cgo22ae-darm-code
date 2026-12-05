; CHECK-LABEL: define amdgpu_kernel void @bench_reordered_loads(
; CHECK-COUNT-2: = select i1
; CHECK: ret void
; GPU End-to-End Benchmark 1: Reordered Global Loads + Commutative Math inside Loop
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare i32 @llvm.amdgcn.workgroup.id.x() #0

define amdgpu_kernel void @bench_reordered_loads(float addrspace(1)* noalias %A,
                                                 float addrspace(1)* noalias %B,
                                                 float addrspace(1)* noalias %C,
                                                 float addrspace(1)* noalias %Out,
                                                 i32 %N) {
entry:
  %bid = call i32 @llvm.amdgcn.workgroup.id.x()
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %base = shl i32 %bid, 8
  %gid = add i32 %base, %tid
  %inb = icmp slt i32 %gid, %N
  br i1 %inb, label %loop.pre, label %exit

loop.pre:
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br label %loop

loop:
  %k = phi i32 [ 0, %loop.pre ], [ %k.next, %if.end ]
  %acc = phi float [ 0.000000e+00, %loop.pre ], [ %acc.next, %if.end ]
  %idx32 = add i32 %gid, %k
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %iA1 = sext i32 %idx32 to i64
  %pA1 = getelementptr inbounds float, float addrspace(1)* %A, i64 %iA1
  %vA1 = load float, float addrspace(1)* %pA1, align 4
  %iB1 = add nsw i64 %iA1, 1
  %pB1 = getelementptr inbounds float, float addrspace(1)* %B, i64 %iB1
  %vB1 = load float, float addrspace(1)* %pB1, align 4
  %pC1 = getelementptr inbounds float, float addrspace(1)* %C, i64 %iA1
  %vC1 = load float, float addrspace(1)* %pC1, align 4
  %m1 = fmul float %vA1, %vB1
  %a1 = fadd float %m1, %vC1
  %r1 = fadd float %acc, %a1
  br label %if.end

if.else:
  ; Reversed load order (C, B, A) and reversed commutative operands!
  %off2 = add nsw i32 %idx32, 2
  %i2 = sext i32 %off2 to i64
  %pC2 = getelementptr inbounds float, float addrspace(1)* %C, i64 %i2
  %vC2 = load float, float addrspace(1)* %pC2, align 4
  %iB2 = add nsw i64 %i2, 1
  %pB2 = getelementptr inbounds float, float addrspace(1)* %B, i64 %iB2
  %vB2 = load float, float addrspace(1)* %pB2, align 4
  %iA2 = add nsw i64 %i2, 2
  %pA2 = getelementptr inbounds float, float addrspace(1)* %A, i64 %iA2
  %vA2 = load float, float addrspace(1)* %pA2, align 4
  %m2 = fmul float %vB2, %vA2
  %a2 = fadd float %vC2, %m2
  %r2 = fadd float %a2, %acc
  br label %if.end

if.end:
  %acc.next = phi float [ %r1, %if.then ], [ %r2, %if.else ]
  %k.next = add nuw nsw i32 %k, 1
  %cond = icmp slt i32 %k.next, 32
  br i1 %cond, label %loop, label %store.out

store.out:
  %g64 = sext i32 %gid to i64
  %pO = getelementptr inbounds float, float addrspace(1)* %Out, i64 %g64
  store float %acc.next, float addrspace(1)* %pO, align 4
  br label %exit

exit:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
