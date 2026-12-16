; RUN: opt -load-pass-plugin=%plugin -passes="cfmelder,verify" -darm-pre-canonicalize=false -darm-cost-mode=cycles -darm-target-profile=gfx1100 -S %s | FileCheck %s
; CHECK-LABEL: define amdgpu_kernel void @noundef_pure_intrinsic_diamond(
; CHECK-NOT: br i1
; CHECK-NOT: call noundef float @llvm.fmuladd.f32
; CHECK: call noundef float @llvm.exp.f32(
; CHECK: call float @llvm.fmuladd.f32(float %
; CHECK: store float
; CHECK: ret void
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-p7:160:256:256:32-p8:128:128:128:48-p9:192:256:256:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7:8:9"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare float @llvm.fmuladd.f32(float, float, float) #0
declare float @llvm.exp.f32(float) #0

define amdgpu_kernel void @noundef_pure_intrinsic_diamond(ptr addrspace(1) noalias %In,
                                                          ptr addrspace(1) noalias %Out) #1 {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = zext i32 %tid to i64
  %pIn = getelementptr inbounds float, ptr addrspace(1) %In, i64 %idx
  %x = load float, ptr addrspace(1) %pIn, align 4
  %cmp = fcmp ogt float %x, 0.000000e+00
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %a1 = fmul float %x, -2.000000e+00
  %e1 = tail call noundef float @llvm.exp.f32(float noundef %a1)
  %f1 = tail call noundef float @llvm.fmuladd.f32(float noundef %e1, float 1.500000e+00, float 1.000000e+00)
  %d1 = fdiv float %f1, %e1
  br label %if.end

if.else:
  %a2 = fmul float %x, 2.000000e+00
  %e2 = tail call noundef float @llvm.exp.f32(float noundef %a2)
  %d2 = fdiv float %e2, 2.500000e+00
  br label %if.end

if.end:
  %res = phi float [ %d1, %if.then ], [ %d2, %if.else ]
  %pOut = getelementptr inbounds float, ptr addrspace(1) %Out, i64 %idx
  store float %res, ptr addrspace(1) %pOut, align 4
  ret void
}

attributes #0 = { nounwind speculatable willreturn memory(none) }
attributes #1 = { "target-cpu"="gfx1100" }
