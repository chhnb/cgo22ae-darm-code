; The planner guards ctlz with a poison-on-zero operand. The later CFG
; cleanup can use a select to discard the result on the other lanes.
; CHECK-AUDIT: AUDIT_GAIN fn=short_alu_guard estimate=2.600000e+01
; CHECK-LABEL: define amdgpu_kernel void @short_alu_guard(
; CHECK: %c = icmp ult i32 %lane, 16
; CHECK-NOT: br
; CHECK: %[[LZ:[0-9]+]] = call i32 @llvm.ctlz.i32(i32 %lane, i1 true)
; CHECK-NEXT: %[[GUARDED:[a-zA-Z0-9.]+]] = select i1 %c, i32 %[[LZ]], i32 undef
; CHECK-NEXT: %[[INPUT:[a-zA-Z0-9.]+]] = select i1 %c, i32 %[[GUARDED]], i32
; CHECK-NEXT: {{.*}} = add i32 %[[INPUT]], %m
; CHECK-NOT: br
; CHECK: store i32
; CHECK-NEXT: ret void

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x()
declare i32 @llvm.ctlz.i32(i32, i1 immarg)

define amdgpu_kernel void @short_alu_guard(i32 addrspace(1)* %out, i32 %m) {
entry:
  %lane = call i32 @llvm.amdgcn.workitem.id.x()
  %c = icmp ult i32 %lane, 16
  br i1 %c, label %left, label %right

left:
  %l0 = call i32 @llvm.ctlz.i32(i32 %lane, i1 true)
  %l1 = add i32 %l0, %m
  %l2 = mul i32 %l1, %l1
  %l3 = xor i32 %l2, %lane
  %l4 = mul i32 %l3, %l3
  br label %exit

right:
  %r0 = and i32 %lane, 63
  %r1 = add i32 %r0, %m
  %r2 = mul i32 %r1, %r1
  %r3 = xor i32 %r2, %lane
  %r4 = mul i32 %r3, %r3
  br label %exit

exit:
  %x = phi i32 [ %l4, %left ], [ %r4, %right ]
  %p = getelementptr i32, i32 addrspace(1)* %out, i32 %lane
  store i32 %x, i32 addrspace(1)* %p
  ret void
}
