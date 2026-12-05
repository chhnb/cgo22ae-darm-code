; CHECK-LABEL: define amdgpu_kernel void @fragmented_ig_pure(
; CHECK-NOT: br i1
; CHECK-COUNT-2: = select i1
; CHECK: store float
; CHECK: ret void
; Case 3: Lightweight pure I-G instructions interspersed with global loads/stores
; DARM splits CFG into multiple predication.split blocks; DDG speculates safe pure I-G ops -> 0 splits!
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @fragmented_ig_pure(float addrspace(1)* noalias %A,
                                              float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %a1 = add i32 %tid, 3
  %a2 = sext i32 %a1 to i64
  %p1 = getelementptr inbounds float, float addrspace(1)* %A, i64 %a2
  %v1 = load float, float addrspace(1)* %p1, align 4
  %m1 = fmul float %v1, 2.000000e+00
  %f1 = fadd float %m1, 5.000000e+00
  %idx1 = sext i32 %tid to i64
  %po1 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx1
  store float %f1, float addrspace(1)* %po1, align 4
  br label %if.end

if.else:
  %b1 = shl i32 %tid, 1
  %b2 = xor i32 %b1, 7
  %b3 = sext i32 %b2 to i64
  %p2 = getelementptr inbounds float, float addrspace(1)* %A, i64 %b3
  %v2 = load float, float addrspace(1)* %p2, align 4
  %m2 = fmul float %v2, 3.000000e+00
  %idx2 = sext i32 %tid to i64
  %po2 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx2
  store float %m2, float addrspace(1)* %po2, align 4
  br label %if.end

if.end:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
