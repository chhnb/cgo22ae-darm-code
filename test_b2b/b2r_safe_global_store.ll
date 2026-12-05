; K2-CHECK: *
; UNIFIED-LABEL: define amdgpu_kernel void @test_b2r_safe_global_store(
; UNIFIED: br i1 %outer_cond, label %[[JOIN:[0-9]+]], label %right.entry
; UNIFIED: right.entry:
; UNIFIED: %[[SIDE:[a-zA-Z0-9._]+]] = getelementptr {{.*}} %side_out,
; UNIFIED-NEXT: store float 3.500000e+00, float addrspace(1)* %[[SIDE]]
; UNIFIED-NEXT: %cR = icmp slt
; UNIFIED-NEXT: br label %[[JOIN]]
; UNIFIED: [[JOIN]]: {{.*}}preds = %right.entry, %entry
; UNIFIED-NEXT: %[[TEST:[0-9]+]] = phi i1 [ true, %entry ], [ %cR, %right.entry ]
; UNIFIED-NEXT: %[[SEL:[0-9]+]] = phi i1 [ true, %entry ], [ false, %right.entry ]
; UNIFIED-NEXT: br i1 %[[TEST]], label %[[SHARED:b2b.shared]], label %merge
; UNIFIED: [[SHARED]]: {{.*}}preds = %[[JOIN]]
; UNIFIED-NOT: %side_out
; UNIFIED-NOT: rr.redun.load
; UNIFIED: %[[VALUE:[a-zA-Z0-9._]+]] = select i1 %[[SEL]], float
; UNIFIED-NEXT: store float %[[VALUE]]
; UNIFIED-NEXT: br label %merge
; UNIFIED: merge:
; UNIFIED-NEXT: ret void
; B2R merge guards global store via predication.split without unsafe speculation.
; CHECK-LABEL: define amdgpu_kernel void @test_b2r_safe_global_store(
; CHECK: predication.split:
; CHECK: store float
; CHECK: predication.tail:
; CHECK: = select i1
; CHECK: merged.bb4:
; CHECK: = select i1
; CHECK: ret void
; Test 10 (P1): Safe B2R Global Store Guard.
; Left is a single BB matching right.inner (heavy global loads + fma + store).
; Right is a region whose entry has a global memory store to %side_out (NOT
; dereferenceable for Left threads!). Original DARM-SW emits unsound
; `rr.redun.load` + `select` + `store` on %side_out (OOB/data-race risk).
; DDG-B2R must NEVER emit `rr.redun.load` on global memory — it either wraps
; the side store in a safe conditional guard or rejects if NetGain < 1.0!
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @test_b2r_safe_global_store(
    float addrspace(1)* noalias %inA,
    float addrspace(1)* noalias %inB,
    float addrspace(1)* noalias %out,
    float addrspace(1)* noalias %side_out,
    i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = zext i32 %tid to i64
  %bit = and i32 %tid, 1
  %outer_cond = icmp eq i32 %bit, 0
  br i1 %outer_cond, label %left.bb, label %right.entry

left.bb:
  %pA1 = getelementptr inbounds float, float addrspace(1)* %inA, i64 %idx
  %pB1 = getelementptr inbounds float, float addrspace(1)* %inB, i64 %idx
  %vA1 = load float, float addrspace(1)* %pA1, align 4
  %vB1 = load float, float addrspace(1)* %pB1, align 4
  %m1 = fmul float %vA1, %vB1
  %a1 = fadd float %m1, 1.250000e+00
  %pO1 = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %a1, float addrspace(1)* %pO1, align 4
  br label %merge

right.entry:
  %pS = getelementptr inbounds float, float addrspace(1)* %side_out, i64 %idx
  store float 3.500000e+00, float addrspace(1)* %pS, align 4
  %cR = icmp slt i32 %tid, %n
  br i1 %cR, label %right.inner, label %right.other

right.inner:
  %pA2 = getelementptr inbounds float, float addrspace(1)* %inA, i64 %idx
  %pB2 = getelementptr inbounds float, float addrspace(1)* %inB, i64 %idx
  %vA2 = load float, float addrspace(1)* %pA2, align 4
  %vB2 = load float, float addrspace(1)* %pB2, align 4
  %m2 = fmul float %vA2, %vB2
  %a2 = fadd float %m2, 2.500000e+00
  %pO2 = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %a2, float addrspace(1)* %pO2, align 4
  br label %merge

right.other:
  br label %merge

merge:
  ret void
}

attributes #0 = { nounwind readnone speculatable }
