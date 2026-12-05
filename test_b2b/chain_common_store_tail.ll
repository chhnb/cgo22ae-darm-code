; RUN: opt -cfmelder -verify -S -run-cfmelding-on-function=__presink_only__ %s | FileCheck --check-prefix=PRE %s
; RUN: opt -cfmelder -verify -S %s | FileCheck %s
;
; Common stores at the end of the chain are sunk before the arm pairs are
; evaluated. Melding similar arithmetic must leave one copy of the store group.
; CHECK-LABEL: define amdgpu_kernel void @chain_common_store_tail(
; CHECK-NOT: store
; CHECK: = sdiv i32
; CHECK-NOT: sdiv
; CHECK-NOT: store
; CHECK: store i32 {{.*}}, i32 addrspace(1)* %out
; CHECK-NEXT: store i32 {{.*}}, i32 addrspace(1)* %out2
; CHECK-NOT: store
; CHECK: ret void
; CHECK-NEXT: }
;
; PRE-LABEL: define amdgpu_kernel void @chain_common_store_tail(
; PRE-NOT: store
; PRE: br i1
; PRE-NOT: store
; PRE: br i1
; PRE-NOT: store
; PRE: join:
; PRE: store i32 {{.*}}, i32 addrspace(1)* %out
; PRE-NEXT: store i32 {{.*}}, i32 addrspace(1)* %out2
; PRE-NOT: store
; PRE: ret void

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @chain_common_store_tail(
    i32 addrspace(1)* noalias %out, i32 addrspace(1)* noalias %out2,
    i32 %x, i32 %y, i32 %z) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %denom = or i32 %tid, 1
  %c0 = icmp ult i32 %tid, 16
  br i1 %c0, label %a, label %next

next:
  %c1 = icmp ult i32 %tid, 32
  br i1 %c1, label %b, label %c

a:
  %a0 = sdiv i32 %x, %denom
  %a1 = add i32 %a0, %tid
  store i32 %a1, i32 addrspace(1)* %out
  store i32 %tid, i32 addrspace(1)* %out2
  br label %join

b:
  %b0 = sdiv i32 %y, %denom
  %b1 = mul i32 %b0, %tid
  store i32 %b1, i32 addrspace(1)* %out
  store i32 %tid, i32 addrspace(1)* %out2
  br label %join

c:
  %c0.div = sdiv i32 %z, %denom
  %c1.xor = xor i32 %c0.div, %tid
  store i32 %c1.xor, i32 addrspace(1)* %out
  store i32 %tid, i32 addrspace(1)* %out2
  br label %join

join:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
