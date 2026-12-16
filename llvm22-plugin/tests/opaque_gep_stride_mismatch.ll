; Verify opaque-pointer GEP safety: float GEP (4B stride) must NEVER merge with double GEP (8B stride).
; CHECK-LABEL: define amdgpu_kernel void @opaque_gep_stride_mismatch(
; CHECK: getelementptr inbounds float, ptr addrspace(1)
; CHECK: getelementptr inbounds double, ptr addrspace(1)
; CHECK: ret void
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-p7:160:256:256:32-p8:128:128:128:48-p9:192:256:256:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7:8:9"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @opaque_gep_stride_mismatch(ptr addrspace(1) noalias %Buf,
                                                      ptr addrspace(1) noalias %Out,
                                                      i32 %N) #1 {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %cmp = icmp slt i32 %tid, %N
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %pf = getelementptr inbounds float, ptr addrspace(1) %Buf, i64 %idx
  %vf = load float, ptr addrspace(1) %pf, align 4
  %d1 = fdiv float %vf, 3.000000e+00
  %o1 = getelementptr inbounds float, ptr addrspace(1) %Out, i64 %idx
  store float %d1, ptr addrspace(1) %o1, align 4
  br label %if.end

if.else:
  %pd = getelementptr inbounds double, ptr addrspace(1) %Buf, i64 %idx
  %vd = load double, ptr addrspace(1) %pd, align 8
  %vf2 = fptrunc double %vd to float
  %d2 = fdiv float %vf2, 5.000000e+00
  %o2 = getelementptr inbounds float, ptr addrspace(1) %Out, i64 %idx
  store float %d2, ptr addrspace(1) %o2, align 4
  br label %if.end

if.end:
  ret void
}

attributes #0 = { nounwind speculatable willreturn memory(none) }
attributes #1 = { "target-cpu"="gfx1100" }
