; XFAIL: *
; The switch and branch arms share non-Join successors before the Join, so
; their arm regions are not disjoint. The unified v7.0 path does not support
; this shape. Legacy K2 can still meld the two blocks via splitExitTerminators.
; K2-CHECK: *
; CHECK-LABEL: define amdgpu_kernel void @b2b_non_diamond_switch_left(
; CHECK: merged.branch.split
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @b2b_non_diamond_branch_left_switch_right(
; CHECK-NOT: br i1
; CHECK-COUNT-1: = select i1
; CHECK: ret void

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
