; XFAIL: *
; The first two branches share successors across the switch and branch arms.
; Legacy B2B merges the two blocks without a pair of disjoint arm regions.
; K2-CHECK: *
; UNIFIED-LABEL: define amdgpu_kernel void @opaque_tail_separate_loop_header_guard(
; UNIFIED-NOT: = select i1
; UNIFIED: ret void
; CHECK-LABEL: define amdgpu_kernel void @b2b_non_diamond_switch_left(
; CHECK: merged.branch.split
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @b2b_non_diamond_branch_left_switch_right(
; CHECK-NOT: br i1
; CHECK-COUNT-1: = select i1
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @opaque_tail_separate_loop_header_guard(
; Separate loop header must not merge (0 selects).
; CHECK-NOT: = select i1
; CHECK: ret void
; Regression test 23:
; 1) Non-diamond single-BB melds where one or both blocks end in SwitchInst
;    (both (SwitchInst, BranchInst) and (BranchInst, SwitchInst), plus negated
;    outer condition unwrap) must merge cleanly via splitExitTerminators
;    without crashing or emitting br(not).
; 2) Opaque-tail else-if melding must reject loop backedges to a separate outer
;    loop header (DT.dominates(TailBB, B0)) and cold loop-exit arms so
;    DecisionGate is never spliced onto a hot loop latch.

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x()

define amdgpu_kernel void @b2b_non_diamond_switch_left(i32 addrspace(1)* %p, i32 addrspace(1)* %out) {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %c = icmp sge i32 %tid, 16
  %not_c = xor i1 %c, true
  br i1 %not_c, label %left, label %right

left:
  %idx1 = add i32 %tid, 1
  %g1 = getelementptr inbounds i32, i32 addrspace(1)* %p, i32 %idx1
  %v1 = load i32, i32 addrspace(1)* %g1, align 4
  store i32 %v1, i32 addrspace(1)* %out, align 4
  switch i32 %v1, label %join [
    i32 0, label %c0
    i32 1, label %c1
  ]

right:
  %idx2 = add i32 %tid, 2
  %g2 = getelementptr inbounds i32, i32 addrspace(1)* %p, i32 %idx2
  %v2 = load i32, i32 addrspace(1)* %g2, align 4
  store i32 %v2, i32 addrspace(1)* %out, align 4
  %cmp = icmp eq i32 %v2, 0
  br i1 %cmp, label %c0, label %c1

c0:
  %phi0 = phi i32 [ %v1, %left ], [ %v2, %right ]
  store i32 %phi0, i32 addrspace(1)* %out, align 4
  br label %join

c1:
  br label %join

join:
  ret void
}

define amdgpu_kernel void @b2b_non_diamond_branch_left_switch_right(i32 addrspace(1)* %p, i32 addrspace(1)* %out) {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %c = icmp slt i32 %tid, 16
  br i1 %c, label %left, label %right

left:
  %idx1 = add i32 %tid, 3
  %g1 = getelementptr inbounds i32, i32 addrspace(1)* %p, i32 %idx1
  %v1 = load i32, i32 addrspace(1)* %g1, align 4
  store i32 %v1, i32 addrspace(1)* %out, align 4
  %cmp = icmp eq i32 %v1, 0
  br i1 %cmp, label %c0, label %c1

right:
  %idx2 = add i32 %tid, 4
  %g2 = getelementptr inbounds i32, i32 addrspace(1)* %p, i32 %idx2
  %v2 = load i32, i32 addrspace(1)* %g2, align 4
  store i32 %v2, i32 addrspace(1)* %out, align 4
  switch i32 %v2, label %join [
    i32 0, label %c0
    i32 1, label %c1
  ]

c0:
  br label %join

c1:
  br label %join

join:
  ret void
}

define amdgpu_kernel void @opaque_tail_separate_loop_header_guard(i32 addrspace(1)* %p, i32 addrspace(1)* %out, i32 %n) {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  br label %while.hdr

while.hdr:
  %iv = phi i32 [ 0, %entry ], [ %next, %b1 ]
  %keep = icmp slt i32 %iv, %n
  br i1 %keep, label %b0, label %join

b0:
  %sum0 = add i32 %tid, %iv
  %c0 = icmp eq i32 %sum0, 7
  br i1 %c0, label %arm0, label %b1

b1:
  %next = add i32 %iv, 1
  %sum1 = xor i32 %tid, %next
  %c1 = icmp eq i32 %sum1, 13
  br i1 %c1, label %arm1, label %while.hdr

arm0:
  %g0 = getelementptr inbounds i32, i32 addrspace(1)* %p, i32 %tid
  %ld0 = load i32, i32 addrspace(1)* %g0, align 4
  store i32 %ld0, i32 addrspace(1)* %out, align 4
  br label %join

arm1:
  %idx1 = add i32 %tid, 1
  %g1 = getelementptr inbounds i32, i32 addrspace(1)* %p, i32 %idx1
  %ld1 = load i32, i32 addrspace(1)* %g1, align 4
  store i32 %ld1, i32 addrspace(1)* %out, align 4
  br label %join

join:
  ret void
}
