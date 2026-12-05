; CHECK-LABEL: define amdgpu_kernel void @adjacent_chain_cascade(
; CHECK-NOT: br i1
; CHECK: sdiv i32
; CHECK-NEXT: store i32
; CHECK-NEXT: ret void
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x()

define amdgpu_kernel void @adjacent_chain_cascade(i32 addrspace(1)* %out,
                                                 i32 %a, i32 %b, i32 %c) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %lo = icmp ult i32 %tid, 16
  br i1 %lo, label %first, label %next

next:
  %mid = icmp ult i32 %tid, 32
  br i1 %mid, label %second, label %third

first:
  %x = sdiv i32 %a, %tid
  store i32 %x, i32 addrspace(1)* %out
  br label %join

second:
  %y = sdiv i32 %b, %tid
  store i32 %y, i32 addrspace(1)* %out
  br label %join

third:
  %z = sdiv i32 %c, %tid
  store i32 %z, i32 addrspace(1)* %out
  br label %join

join:
  ret void
}
