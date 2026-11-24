; Case 7: High VGPR live-range trap (many distinct live inputs across cheap ALU ops)
; Merging unrelated cheap ops holds both sides' live operands simultaneously, inflating VGPRs.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @vgpr_pressure_trap(float addrspace(1)* noalias %In,
                                              float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %i0 = add i64 %idx, 0
  %i1 = add i64 %idx, 1
  %i2 = add i64 %idx, 2
  %i3 = add i64 %idx, 3
  %p0 = getelementptr inbounds float, float addrspace(1)* %In, i64 %i0
  %p1 = getelementptr inbounds float, float addrspace(1)* %In, i64 %i1
  %p2 = getelementptr inbounds float, float addrspace(1)* %In, i64 %i2
  %p3 = getelementptr inbounds float, float addrspace(1)* %In, i64 %i3
  %a0 = load float, float addrspace(1)* %p0, align 4
  %a1 = load float, float addrspace(1)* %p1, align 4
  %a2 = load float, float addrspace(1)* %p2, align 4
  %a3 = load float, float addrspace(1)* %p3, align 4
  %s0 = fadd float %a0, %a1
  %s1 = fadd float %a2, %a3
  %s2 = fmul float %s0, %s1
  %po1 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %s2, float addrspace(1)* %po1, align 4
  br label %if.end

if.else:
  ; Only cheap scalar math on completely different indices / integer bitwise ops
  %t0 = xor i32 %tid, 17
  %t1 = add i32 %t0, 5
  %t2 = mul i32 %t1, 3
  %t3 = xor i32 %t2, 99
  %f0 = sitofp i32 %t3 to float
  %f1 = fsub float %f0, 1.000000e+00
  %po2 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %f1, float addrspace(1)* %po2, align 4
  br label %if.end

if.end:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
