; Non-gfx906 target (gfx90a): -darm-cost-mode=cycles must report_fatal_error;
; -darm-cost-mode=insts must succeed and merge the divergent diamond.
; CHECK-LABEL: define amdgpu_kernel void @non_gfx906_kernel(
; CHECK-NOT: br i1
; CHECK: = select i1
; CHECK: fdiv float
; CHECK: ret void

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @non_gfx906_kernel(float addrspace(1)* %in, float addrspace(1)* %out) #1 {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %gep = getelementptr inbounds float, float addrspace(1)* %in, i32 %tid
  %x = load float, float addrspace(1)* %gep, align 4
  %cmp = fcmp ogt float %x, 0.000000e+00
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %d1 = fdiv float %x, 3.000000e+00
  br label %if.end

if.else:
  %d2 = fdiv float %x, 5.000000e+00
  br label %if.end

if.end:
  %res = phi float [ %d1, %if.then ], [ %d2, %if.else ]
  %ogep = getelementptr inbounds float, float addrspace(1)* %out, i32 %tid
  store float %res, float addrspace(1)* %ogep, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable }
attributes #1 = { nounwind "target-cpu"="gfx90a" }
