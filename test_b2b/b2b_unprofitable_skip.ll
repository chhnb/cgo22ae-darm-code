; Unprofitable merge: must NOT merge (keep original divergent branch and 0 selects).
; CHECK-LABEL: define amdgpu_kernel void @unprofitable_trap(
; CHECK: br i1
; CHECK-NOT: = select i1
; CHECK: ret void
; Case 4: Unprofitable merge trap (unrelated operands on cheap ALU + incompatible side effects)
; DARM blindly commits merges that add selects and split CFG; DDG NetGain rejects cleanly!
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @unprofitable_trap(i32 addrspace(1)* noalias %OutI,
                                             float addrspace(1)* noalias %OutF,
                                             i32 %a, i32 %b, i32 %c, i32 %d,
                                             float %fx, float %fy) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %t1 = add i32 %a, %b
  %t2 = xor i32 %t1, %tid
  %pI = getelementptr inbounds i32, i32 addrspace(1)* %OutI, i64 %idx
  store i32 %t2, i32 addrspace(1)* %pI, align 4
  br label %if.end

if.else:
  %u1 = add i32 %c, %d
  %u2 = sub i32 %u1, %tid
  %f1 = sitofp i32 %u2 to float
  %f2 = fadd float %f1, %fx
  %f3 = fmul float %f2, %fy
  %pF = getelementptr inbounds float, float addrspace(1)* %OutF, i64 %idx
  store float %f3, float addrspace(1)* %pF, align 4
  br label %if.end

if.end:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
