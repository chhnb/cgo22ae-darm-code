; The true edge of the last dispatch is empty. Preserve the direct exit
; when the outer condition is false and the skip condition is true.
; CHECK-LABEL: define amdgpu_kernel void @chain_empty_false_speculative(
; CHECK: entry:
; CHECK: %c = icmp ult i32 %tid, 16
; CHECK-NEXT: %[[SKIP:[0-9]+]] = icmp eq i32 %n, 7
; CHECK-NEXT: %[[BYPASS:[a-zA-Z0-9.]+]] = select i1 %c, i1 false, i1 %[[SKIP]]
; CHECK-NEXT: br i1 %[[BYPASS]], label %[[JOIN:merged.bb[0-9]+]], label %[[SHARED:merged.bb[0-9]+]]
; CHECK-NOT: next:
; CHECK: [[SHARED]]: {{.*}}preds = %entry
; CHECK-NEXT: %[[SEL:[a-zA-Z0-9.]+]] = select i1 %c, i32 %a, i32 %b
; CHECK-NEXT: %[[DIV:[0-9]+]] = sdiv i32 %[[SEL]], %denom
; CHECK-NEXT: store i32 %[[DIV]], i32 addrspace(1)* %out
; CHECK-NEXT: br label %[[JOIN]]
; CHECK: [[JOIN]]: {{.*}}preds = %entry, %[[SHARED]]
; CHECK-NEXT: ret void
; CHECK-NEXT: }
;
; CHECK-LABEL: define amdgpu_kernel void @chain_empty_false_short_circuit(
; CHECK: entry:
; CHECK: br i1 %c, label %[[J:[0-9]+]], label %next
; CHECK: next: {{.*}}preds = %entry
; CHECK-NEXT: store i32 %tid, i32 addrspace(1)* %side
; CHECK-NEXT: %skip = icmp ult i32 %tid, 32
; CHECK-NEXT: %[[NOT:[0-9]+]] = xor i1 %skip, true
; CHECK-NEXT: br label %[[J]]
; CHECK: [[J]]: {{.*}}preds = %next, %entry
; CHECK-NEXT: %[[TAKE:[0-9]+]] = phi i1 [ true, %entry ], [ %[[NOT]], %next ]
; CHECK-NEXT: %[[SEL:[0-9]+]] = phi i1 [ true, %entry ], [ false, %next ]
; CHECK-NEXT: br i1 %[[TAKE]], label %[[SHARED:b2b.shared]], label %join
; CHECK: [[SHARED]]: {{.*}}preds = %[[J]]
; CHECK-NEXT: %[[VALUE:[a-zA-Z0-9.]+]] = select i1 %[[SEL]], i32 %a, i32 %b
; CHECK-NEXT: %[[DIV:[0-9]+]] = sdiv i32 %[[VALUE]], %denom
; CHECK-NEXT: store i32 %[[DIV]], i32 addrspace(1)* %out
; CHECK-NEXT: br label %join
; CHECK: join:
; CHECK-NEXT: ret void
; CHECK-NEXT: }

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @chain_empty_false_speculative(
    i32 addrspace(1)* %out, i32 %a, i32 %b, i32 noundef %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %denom = or i32 %tid, 1
  %c = icmp ult i32 %tid, 16
  br i1 %c, label %left, label %next

next:
  %skip = icmp eq i32 %n, 7
  br i1 %skip, label %join, label %right

left:
  %x = sdiv i32 %a, %denom
  store i32 %x, i32 addrspace(1)* %out
  br label %join

right:
  %y = sdiv i32 %b, %denom
  store i32 %y, i32 addrspace(1)* %out
  br label %join

join:
  ret void
}

define amdgpu_kernel void @chain_empty_false_short_circuit(
    i32 addrspace(1)* noalias %out, i32 addrspace(1)* noalias %side,
    i32 %a, i32 %b) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %denom = or i32 %tid, 1
  %c = icmp ult i32 %tid, 16
  br i1 %c, label %left, label %next

next:
  store i32 %tid, i32 addrspace(1)* %side
  %skip = icmp ult i32 %tid, 32
  br i1 %skip, label %join, label %right

left:
  %x = sdiv i32 %a, %denom
  store i32 %x, i32 addrspace(1)* %out
  br label %join

right:
  %y = sdiv i32 %b, %denom
  store i32 %y, i32 addrspace(1)* %out
  br label %join

join:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
