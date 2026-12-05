; Branch-flip-aware R2R merge collapses 2 divergent regions into 1 merged region.
; CHECK-LABEL: define amdgpu_kernel void @test_r2r_flipped_branch(
; CHECK: br i1
; CHECK: merged.bb
; CHECK: = select i1
; CHECK: ret void
; Test 09 (P2): Branch-Flip-Aware R2R Isomorphism.
; Left region has if (cL) then { load + fmul + store } else skip (True -> body, False -> join).
; Right region has if (cR) then skip else { load + fmul + store } (True -> join, False -> body).
; Original DARM-SW fails RegionComparator (0 merges) due to swapped successor order;
; DDG-R2R matches them with branch inversion (r2r.flip.cond) and merges both regions!
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @test_r2r_flipped_branch(
    float addrspace(1)* noalias %inA,
    float addrspace(1)* noalias %inB,
    float addrspace(1)* noalias %out,
    i32 %thresh) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = zext i32 %tid to i64
  %bit = and i32 %tid, 1
  %outer_cond = icmp eq i32 %bit, 0
  br i1 %outer_cond, label %left.entry, label %right.entry

left.entry:
  %pA1 = getelementptr inbounds float, float addrspace(1)* %inA, i64 %idx
  %vA1 = load float, float addrspace(1)* %pA1, align 4
  %cL = icmp slt i32 %tid, %thresh
  br i1 %cL, label %left.body, label %left.exit

left.body:
  %pB1 = getelementptr inbounds float, float addrspace(1)* %inB, i64 %idx
  %vB1 = load float, float addrspace(1)* %pB1, align 4
  %m1 = fmul float %vA1, %vB1
  %a1 = fadd float %m1, 1.250000e+00
  %pO1 = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %a1, float addrspace(1)* %pO1, align 4
  br label %left.exit

left.exit:
  br label %merge

right.entry:
  %pA2 = getelementptr inbounds float, float addrspace(1)* %inA, i64 %idx
  %vA2 = load float, float addrspace(1)* %pA2, align 4
  %cR = icmp sge i32 %tid, %thresh
  br i1 %cR, label %right.exit, label %right.body

right.body:
  %pB2 = getelementptr inbounds float, float addrspace(1)* %inB, i64 %idx
  %vB2 = load float, float addrspace(1)* %pB2, align 4
  %m2 = fmul float %vA2, %vB2
  %a2 = fadd float %m2, 2.500000e+00
  %pO2 = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %a2, float addrspace(1)* %pO2, align 4
  br label %right.exit

right.exit:
  br label %merge

merge:
  ret void
}

attributes #0 = { nounwind readnone speculatable }
