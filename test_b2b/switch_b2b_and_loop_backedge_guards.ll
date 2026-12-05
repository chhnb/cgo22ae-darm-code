; K2-CHECK: *
; UNIFIED-LABEL: define amdgpu_kernel void @opaque_tail_separate_loop_header_guard(
; UNIFIED-NOT: = select i1
; UNIFIED: ret void
; CHECK-LABEL: define amdgpu_kernel void @opaque_tail_separate_loop_header_guard(
; Separate loop header must not merge (0 selects).
; CHECK-NOT: = select i1
; CHECK: ret void

; Reject opaque-tail loop backedges to a separate outer loop header and
; cold loop-exit arms so DecisionGate is never spliced onto a hot loop latch.

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x()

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
