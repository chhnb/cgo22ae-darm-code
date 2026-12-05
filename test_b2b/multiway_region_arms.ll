; CHECK-LABEL: define amdgpu_kernel void @test_switch_4way_triangle_arms(
; CHECK: merged.bb
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @test_ladder_region_arms(
; CHECK: merged.bb
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @test_switch_diamond_arms_with_internal_phi(
; CHECK: merged.bb
; CHECK: ret void
; Case 18: Multi-Way Isomorphic Multi-Block Acyclic SESE Region-Arm Melding
; Covers:
;   1) 4-way switch with isomorphic 2-block short-circuit triangle arms + default
;      (all 4 arms merge into 1 2-block region across 2 balanced rounds).
;   2) 3-arm general ladder with isomorphic 2-block triangle arms + fallthrough.
;   3) 3-way switch with isomorphic 4-block SESE diamond arms containing internal
;      PHINodes AND polarity-flipped internal branch conditions.

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() nounwind readnone

; Test 1: 4-way switch with 2-block short-circuit triangle arms (CED switch archetype)
define amdgpu_kernel void @test_switch_4way_triangle_arms(i32 addrspace(1)* %arr, i8 addrspace(1)* %sel, i32 addrspace(1)* %out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %sptr = getelementptr inbounds i8, i8 addrspace(1)* %sel, i32 %tid
  %tag = load i8, i8 addrspace(1)* %sptr, align 1
  %mptr = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %tid
  %mag = load i32, i32 addrspace(1)* %mptr, align 4
  switch i8 %tag, label %join [
    i8 0, label %c0.head
    i8 1, label %c1.head
    i8 2, label %c2.head
    i8 3, label %c3.head
  ]

c0.head:
  %i0a = add i32 %tid, 1
  %p0a = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i0a
  %v0a = load i32, i32 addrspace(1)* %p0a, align 4
  %cmp0a = icmp sgt i32 %mag, %v0a
  br i1 %cmp0a, label %c0.body, label %join

c0.body:
  %i0b = add i32 %tid, 2
  %p0b = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i0b
  %v0b = load i32, i32 addrspace(1)* %p0b, align 4
  %cmp0b = icmp sgt i32 %mag, %v0b
  %r0 = select i1 %cmp0b, i32 %mag, i32 0
  br label %join

c1.head:
  %i1a = add i32 %tid, 3
  %p1a = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i1a
  %v1a = load i32, i32 addrspace(1)* %p1a, align 4
  %cmp1a = icmp sgt i32 %mag, %v1a
  br i1 %cmp1a, label %c1.body, label %join

c1.body:
  %i1b = add i32 %tid, 4
  %p1b = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i1b
  %v1b = load i32, i32 addrspace(1)* %p1b, align 4
  %cmp1b = icmp sgt i32 %mag, %v1b
  %r1 = select i1 %cmp1b, i32 %mag, i32 0
  br label %join

c2.head:
  %i2a = add i32 %tid, 5
  %p2a = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i2a
  %v2a = load i32, i32 addrspace(1)* %p2a, align 4
  %cmp2a = icmp sgt i32 %mag, %v2a
  br i1 %cmp2a, label %c2.body, label %join

c2.body:
  %i2b = add i32 %tid, 6
  %p2b = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i2b
  %v2b = load i32, i32 addrspace(1)* %p2b, align 4
  %cmp2b = icmp sgt i32 %mag, %v2b
  %r2 = select i1 %cmp2b, i32 %mag, i32 0
  br label %join

c3.head:
  %i3a = add i32 %tid, 7
  %p3a = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i3a
  %v3a = load i32, i32 addrspace(1)* %p3a, align 4
  %cmp3a = icmp sgt i32 %mag, %v3a
  br i1 %cmp3a, label %c3.body, label %join

c3.body:
  %i3b = add i32 %tid, 8
  %p3b = getelementptr inbounds i32, i32 addrspace(1)* %arr, i32 %i3b
  %v3b = load i32, i32 addrspace(1)* %p3b, align 4
  %cmp3b = icmp sgt i32 %mag, %v3b
  %r3 = select i1 %cmp3b, i32 %mag, i32 0
  br label %join

join:
  %res = phi i32 [ %mag, %entry ], [ 0, %c0.head ], [ %r0, %c0.body ], [ 0, %c1.head ], [ %r1, %c1.body ], [ 0, %c2.head ], [ %r2, %c2.body ], [ 0, %c3.head ], [ %r3, %c3.body ]
  %optr = getelementptr inbounds i32, i32 addrspace(1)* %out, i32 %tid
  store i32 %res, i32 addrspace(1)* %optr, align 4
  ret void
}

; Test 2: 3-arm general ladder with 2-block triangle arms + fallthrough (CED halo archetype)
define amdgpu_kernel void @test_ladder_region_arms(float addrspace(1)* %in, float addrspace(1)* %out, i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %c0 = icmp eq i32 %tid, 0
  br i1 %c0, label %arm0.entry, label %disp1

disp1:
  %c1 = icmp eq i32 %tid, %n
  br i1 %c1, label %arm1.entry, label %join

; Keep arm 0 as a region so only disp1 extends the ladder at entry.
arm0.entry:
  br label %arm0.head

arm0.head:
  %p0 = getelementptr inbounds float, float addrspace(1)* %in, i32 %tid
  %v0 = load float, float addrspace(1)* %p0, align 4
  %g0 = fcmp ogt float %v0, 0.000000e+00
  br i1 %g0, label %arm0.sub, label %join

arm0.sub:
  %p0s = getelementptr inbounds float, float addrspace(1)* %in, i32 1
  %v0s = load float, float addrspace(1)* %p0s, align 4
  %s0 = fadd float %v0, %v0s
  br label %join

arm1.entry:
  br label %arm1.head

arm1.head:
  %idx1 = add i32 %tid, 1
  %p1 = getelementptr inbounds float, float addrspace(1)* %in, i32 %idx1
  %v1 = load float, float addrspace(1)* %p1, align 4
  %g1 = fcmp ogt float %v1, 1.000000e+00
  br i1 %g1, label %arm1.sub, label %join

arm1.sub:
  %p1s = getelementptr inbounds float, float addrspace(1)* %in, i32 2
  %v1s = load float, float addrspace(1)* %p1s, align 4
  %s1 = fadd float %v1, %v1s
  br label %join

join:
  %res = phi float [ 0.000000e+00, %disp1 ], [ %v0, %arm0.head ], [ %s0, %arm0.sub ], [ %v1, %arm1.head ], [ %s1, %arm1.sub ]
  %optr = getelementptr inbounds float, float addrspace(1)* %out, i32 %tid
  store float %res, float addrspace(1)* %optr, align 4
  ret void
}

; Test 3: 3-way switch with isomorphic 4-block SESE diamond arms containing
; internal PHINodes and polarity-flipped branch conditions.
define amdgpu_kernel void @test_switch_diamond_arms_with_internal_phi(double addrspace(1)* %in, i32 addrspace(1)* %tagp, double addrspace(1)* %out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %tp = getelementptr inbounds i32, i32 addrspace(1)* %tagp, i32 %tid
  %tag = load i32, i32 addrspace(1)* %tp, align 4
  %xp = getelementptr inbounds double, double addrspace(1)* %in, i32 %tid
  %x = load double, double addrspace(1)* %xp, align 8
  switch i32 %tag, label %join [
    i32 0, label %d0.head
    i32 1, label %d1.head
  ]

d0.head:
  %c0 = fcmp ogt double %x, 0.000000e+00
  br i1 %c0, label %d0.t, label %d0.f

d0.t:
  %d0t = fdiv double %x, 3.000000e+00
  br label %d0.tail

d0.f:
  %d0f = fdiv double %x, 5.000000e+00
  br label %d0.tail

d0.tail:
  %p0 = phi double [ %d0t, %d0.t ], [ %d0f, %d0.f ]
  %m0 = fmul double %p0, %x
  %o0 = fadd double %m0, 1.000000e+00
  br label %join

d1.head:
  %c1 = fcmp ole double %x, 1.000000e+00
  br i1 %c1, label %d1.f, label %d1.t

d1.t:
  %d1t = fdiv double %x, 7.000000e+00
  br label %d1.tail

d1.f:
  %d1f = fdiv double %x, 9.000000e+00
  br label %d1.tail

d1.tail:
  %p1 = phi double [ %d1t, %d1.t ], [ %d1f, %d1.f ]
  %m1 = fmul double %p1, %x
  %o1 = fadd double %m1, 2.000000e+00
  br label %join

join:
  %res = phi double [ 0.000000e+00, %entry ], [ %o0, %d0.tail ], [ %o1, %d1.tail ]
  %op = getelementptr inbounds double, double addrspace(1)* %out, i32 %tid
  store double %res, double addrspace(1)* %op, align 8
  ret void
}
