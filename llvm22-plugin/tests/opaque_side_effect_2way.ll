; RUN: opt -load-pass-plugin=%plugin -passes=cfmelder -darm-pre-canonicalize=false -darm-cost-mode=insts -S %s | FileCheck %s
; Shared loads + fdiv merged; incompatible middle stores stay in 2-way guarded split.
; CHECK-LABEL: define amdgpu_kernel void @side_effect_2way(
; CHECK: fdiv float
; CHECK: br i1
; CHECK: b2b.then:
; CHECK: b2b.else:
; CHECK: ret void
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-p7:160:256:256:32-p8:128:128:128:48-p9:192:256:256:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-G1-ni:7:8:9"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @side_effect_2way(ptr addrspace(1) noalias %A,
                                            ptr addrspace(1) noalias %B,
                                            ptr addrspace(1) noalias %LogI,
                                            ptr addrspace(1) noalias %LogF,
                                            ptr addrspace(1) noalias %Out) #1 {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %pA1 = getelementptr inbounds float, ptr addrspace(1) %A, i64 %idx
  %vA1 = load float, ptr addrspace(1) %pA1, align 4
  %d1 = fdiv float %vA1, 3.000000e+00
  %pLI = getelementptr inbounds i32, ptr addrspace(1) %LogI, i64 %idx
  store i32 %tid, ptr addrspace(1) %pLI, align 4
  %pB1 = getelementptr inbounds float, ptr addrspace(1) %B, i64 %idx
  %vB1 = load float, ptr addrspace(1) %pB1, align 4
  %r1 = fadd float %d1, %vB1
  %pO1 = getelementptr inbounds float, ptr addrspace(1) %Out, i64 %idx
  store float %r1, ptr addrspace(1) %pO1, align 4
  br label %if.end

if.else:
  %pA2 = getelementptr inbounds float, ptr addrspace(1) %A, i64 %idx
  %vA2 = load float, ptr addrspace(1) %pA2, align 4
  %d2 = fdiv float %vA2, 5.000000e+00
  %pLF = getelementptr inbounds float, ptr addrspace(1) %LogF, i64 %idx
  store float %d2, ptr addrspace(1) %pLF, align 4
  %pB2 = getelementptr inbounds float, ptr addrspace(1) %B, i64 %idx
  %vB2 = load float, ptr addrspace(1) %pB2, align 4
  %r2 = fadd float %d2, %vB2
  %pO2 = getelementptr inbounds float, ptr addrspace(1) %Out, i64 %idx
  store float %r2, ptr addrspace(1) %pO2, align 4
  br label %if.end

if.end:
  ret void
}

attributes #0 = { nounwind speculatable willreturn memory(none) }
attributes #1 = { "target-cpu"="gfx1100" }
