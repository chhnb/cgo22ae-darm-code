; Uniform branch: must NOT merge (keep branch and 0 selects).
; CHECK-LABEL: define amdgpu_kernel void @uniform_branch_kernel(
; CHECK: br i1
; CHECK-NOT: = select i1
; CHECK: ret void
; Case 6: Uniform branch (depends only on kernel arg %mode, zero SIMT divergence)
; DARM forgets to check GPUDivergenceAnalysis and unnecessarily merges; DDG skips it!
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @uniform_branch_kernel(float addrspace(1)* noalias %A,
                                                 float addrspace(1)* noalias %Out,
                                                 i32 %mode) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %cmp = icmp eq i32 %mode, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %p1 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %v1 = load float, float addrspace(1)* %p1, align 4
  %r1 = fmul float %v1, 2.000000e+00
  %po1 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %r1, float addrspace(1)* %po1, align 4
  br label %if.end

if.else:
  %p2 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %v2 = load float, float addrspace(1)* %p2, align 4
  %r2 = fmul float %v2, 3.000000e+00
  %po2 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %r2, float addrspace(1)* %po2, align 4
  br label %if.end

if.end:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
