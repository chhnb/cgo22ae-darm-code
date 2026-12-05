; CHECK-LABEL: define amdgpu_kernel void @commutative_chain(
; CHECK-NOT: br i1
; CHECK-COUNT-1: = select i1
; CHECK: store float
; CHECK: ret void
; Case 2: Commutative operand chains + MergeBB PHI anchor
; Demonstrates commutative operand swapping & Select CSE avoiding redundant v_cndmask.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @commutative_chain(float addrspace(1)* noalias %A,
                                             float addrspace(1)* noalias %B,
                                             float addrspace(1)* noalias %C,
                                             float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %pA = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %pB = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %pC = getelementptr inbounds float, float addrspace(1)* %C, i64 %idx
  %x = load float, float addrspace(1)* %pA, align 4
  %y = load float, float addrspace(1)* %pB, align 4
  %z = load float, float addrspace(1)* %pC, align 4
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %t1 = fadd float %x, %y
  %t2 = fmul float %t1, %z
  %t3 = fadd float %t2, %x
  %t4 = fmul float %t3, 2.000000e+00
  %t5 = fadd float %t4, 1.000000e+00
  br label %if.end

if.else:
  ; Reversed commutative operands at every step!
  %u1 = fadd float %y, %x
  %u2 = fmul float %z, %u1
  %u3 = fadd float %x, %u2
  %u4 = fmul float 2.000000e+00, %u3
  %u5 = fadd float 3.000000e+00, %u4
  br label %if.end

if.end:
  %res = phi float [ %t5, %if.then ], [ %u5, %if.else ]
  %pO = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %res, float addrspace(1)* %pO, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
