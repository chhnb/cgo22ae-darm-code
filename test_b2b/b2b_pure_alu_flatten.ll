; Pure ALU diamond flattened into a single block with selects.
; CHECK-LABEL: define amdgpu_kernel void @pure_alu_vgpr_bloat(
; CHECK-NOT: br i1
; CHECK: = select i1
; CHECK: store i32
; CHECK: ret void
; Case 8: Pure cheap ALU with completely disjoint operands across branches
; Merging forces holding both branches' live values simultaneously + adds 2 selects per op.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @pure_alu_vgpr_bloat(i32 addrspace(1)* noalias %Out,
                                               i32 %a0, i32 %a1, i32 %a2, i32 %a3,
                                               i32 %b0, i32 %b1, i32 %b2, i32 %b3) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %x0 = add i32 %tid, %a0
  %x1 = add i32 %tid, %a1
  %x2 = add i32 %tid, %a2
  %x3 = add i32 %tid, %a3
  %y0 = xor i32 %tid, %b0
  %y1 = xor i32 %tid, %b1
  %y2 = xor i32 %tid, %b2
  %y3 = xor i32 %tid, %b3
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %l1 = add i32 %x0, %x1
  %l2 = sub i32 %x2, %x3
  %l3 = xor i32 %l1, %l2
  %l4 = add i32 %l3, %x0
  %l5 = sub i32 %l4, %x3
  br label %if.end

if.else:
  %r1 = add i32 %y0, %y1
  %r2 = sub i32 %y2, %y3
  %r3 = or i32 %r1, %r2
  %r4 = add i32 %r3, %y0
  %r5 = sub i32 %r4, %y3
  br label %if.end

if.end:
  %res = phi i32 [ %l5, %if.then ], [ %r5, %if.else ]
  %po = getelementptr inbounds i32, i32 addrspace(1)* %Out, i64 %idx
  store i32 %res, i32 addrspace(1)* %po, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
