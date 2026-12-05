; CHECK-LABEL: define amdgpu_kernel void @test_fp32_horner_const_select(
; CHECK-NOT: br i1
; CHECK-COUNT-1: = select i1
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @test_sequential_multiway_ladders(
; CHECK-NOT: br i1
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @test_incomparable_sibling_subregions(
; CHECK: sibA.head:
; CHECK: sibB.head:
; CHECK: ret void
; Regression tests for:
;   1. ISS-06: FP32 Horner-polynomial diamond with differing non-inline literal
;      constants on both arms (merging requires v_mov_b32 + v_cndmask_b32 per
;      coefficient, which must be rejected as unprofitable on AMDGPU).
;   2. ISS-07: Multiple sequential disjoint 3-arm ladders (verifies batched
;      MultiWayMelder wave transformation produces valid, invariant-clean IR).
;   3. BUG-03: Unstructured sibling sub-regions dominated by one branch arm
;      whose entries are incomparable in dominance (must not assert-crash in
;      RegionAnalyzer::findMergeableRegions).

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() nounwind readnone

; Case 1 (ISS-06): Divergent FP32 Horner polynomials with distinct non-inline
; literal coefficients. On AMDGPU GCN, each const-const select costs v_mov_b32
; + v_cndmask_b32 (2 VALU), exceeding the 1-cycle FP32 fmul/fadd savings.
define amdgpu_kernel void @test_fp32_horner_const_select(float addrspace(1)* %in, float addrspace(1)* %out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %gep.in = getelementptr inbounds float, float addrspace(1)* %in, i32 %tid
  %x = load float, float addrspace(1)* %gep.in, align 4
  %cmp = fcmp olt float %x, 2.500000e+00
  br i1 %cmp, label %left, label %right

left:
  %l1 = fmul float %x, 0x3FD45FCA80000000
  %l2 = fadd float %l1, 0xBFBC639840000000
  %l3 = fmul float %x, %l2
  %l4 = fadd float %l3, 0x3FA22A3660000000
  %l5 = fmul float %x, %l4
  %l6 = fadd float %l5, 0xBFD7D24100000000
  %l7 = fmul float %x, %l6
  %l8 = fadd float %l7, 0x3FDA8D00A0000000
  %l9 = fmul float %x, %l8
  %l10 = fadd float %l9, 0x3FC02660E0000000
  br label %join

right:
  %r1 = fmul float %x, 0x4023A0EFC0000000
  %r2 = fadd float %r1, 0xC054526560000000
  %r3 = fmul float %x, %r2
  %r4 = fadd float %r3, 0xC067135CE0000000
  %r5 = fmul float %x, %r4
  %r6 = fadd float %r5, 0x407E384EA0000000
  %r7 = fmul float %x, %r6
  %r8 = fadd float %r7, 0xC090046160000000
  %r9 = fmul float %x, %r8
  %r10 = fadd float %r9, 0x403670E240000000
  br label %join

join:
  %res = phi float [ %l10, %left ], [ %r10, %right ]
  %gep.out = getelementptr inbounds float, float addrspace(1)* %out, i32 %tid
  store float %res, float addrspace(1)* %gep.out, align 4
  ret void
}

; Case 2 (ISS-07): Back-to-back sequential 3-arm FP64 ladders verifying batched
; wave transformation and sound DT/PDT/LI/GPUDA updates.
define amdgpu_kernel void @test_sequential_multiway_ladders(double addrspace(1)* %a, double addrspace(1)* %out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %gep = getelementptr inbounds double, double addrspace(1)* %a, i32 %tid
  %x = load double, double addrspace(1)* %gep, align 8
  %c1 = fcmp olt double %x, 1.000000e+00
  br i1 %c1, label %a0, label %d1

d1:
  %c2 = fcmp olt double %x, 2.000000e+00
  br i1 %c2, label %a1, label %a2

a0:
  %v0a = fdiv double %x, 3.000000e+00
  %v0b = fmul double %v0a, %x
  %v0c = fadd double %v0b, 1.000000e+00
  br label %j1

a1:
  %v1a = fdiv double %x, 5.000000e+00
  %v1b = fmul double %v1a, %x
  %v1c = fadd double %v1b, 2.000000e+00
  br label %j1

a2:
  %v2a = fdiv double %x, 7.000000e+00
  %v2b = fmul double %v2a, %x
  %v2c = fadd double %v2b, 4.000000e+00
  br label %j1

j1:
  %y = phi double [ %v0c, %a0 ], [ %v1c, %a1 ], [ %v2c, %a2 ]
  %c3 = fcmp olt double %y, 1.000000e+00
  br i1 %c3, label %b0, label %d2

d2:
  %c4 = fcmp olt double %y, 2.000000e+00
  br i1 %c4, label %b1, label %b2

b0:
  %w0a = fdiv double %y, 3.000000e+00
  %w0b = fmul double %w0a, %y
  %w0c = fadd double %w0b, 1.000000e+00
  br label %j2

b1:
  %w1a = fdiv double %y, 5.000000e+00
  %w1b = fmul double %w1a, %y
  %w1c = fadd double %w1b, 2.000000e+00
  br label %j2

b2:
  %w2a = fdiv double %y, 7.000000e+00
  %w2b = fmul double %w2a, %y
  %w2c = fadd double %w2b, 4.000000e+00
  br label %j2

j2:
  %z = phi double [ %w0c, %b0 ], [ %w1c, %b1 ], [ %w2c, %b2 ]
  %gep.out = getelementptr inbounds double, double addrspace(1)* %out, i32 %tid
  store double %z, double addrspace(1)* %gep.out, align 8
  ret void
}

; Case 3 (BUG-03): Sibling incomparable sub-regions under one arm of an outer
; divergent branch (with an early exit breaking single-region enclosure).
define amdgpu_kernel void @test_incomparable_sibling_subregions(float addrspace(1)* %a, float addrspace(1)* %out, i32 %flag) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %gep = getelementptr inbounds float, float addrspace(1)* %a, i32 %tid
  %x = load float, float addrspace(1)* %gep, align 4
  %c0 = fcmp ogt float %x, 0.000000e+00
  br i1 %c0, label %left.head, label %right.arm

left.head:
  %c1 = fcmp ogt float %x, 1.000000e+00
  br i1 %c1, label %sibA.head, label %sibB.head

sibA.head:
  %ca = fcmp ogt float %x, 2.000000e+00
  br i1 %ca, label %sibA.t, label %sibA.f

sibA.t:
  %va1 = fmul float %x, 2.000000e+00
  br label %sibA.join

sibA.f:
  %va2 = fadd float %x, 1.000000e+00
  br label %sibA.join

sibA.join:
  %va = phi float [ %va1, %sibA.t ], [ %va2, %sibA.f ]
  %cexit = icmp eq i32 %flag, 0
  br i1 %cexit, label %early.ret, label %outer.join

sibB.head:
  %cb = fcmp ogt float %x, 5.000000e-01
  br i1 %cb, label %sibB.t, label %sibB.f

sibB.t:
  %vb1 = fmul float %x, 4.000000e+00
  br label %sibB.join

sibB.f:
  %vb2 = fadd float %x, 2.000000e+00
  br label %sibB.join

sibB.join:
  %vb = phi float [ %vb1, %sibB.t ], [ %vb2, %sibB.f ]
  br label %outer.join

right.arm:
  %vr = fsub float 1.000000e+00, %x
  br label %outer.join

outer.join:
  %res = phi float [ %va, %sibA.join ], [ %vb, %sibB.join ], [ %vr, %right.arm ]
  %gep.out = getelementptr inbounds float, float addrspace(1)* %out, i32 %tid
  store float %res, float addrspace(1)* %gep.out, align 4
  ret void

early.ret:
  ret void
}
