; CHECK-LABEL: define amdgpu_kernel void @reordered_loads_alu(
; CHECK-NOT: br i1
; CHECK-COUNT-3: = select i1
; CHECK: store float
; CHECK: ret void
; Case 1: Reordered independent global loads + shared ALU + coalesced store
; Demonstrates DDG breaking 1D sequence order and coalescing loads by underlying object.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @reordered_loads_alu(float addrspace(1)* noalias %A,
                                               float addrspace(1)* noalias %B,
                                               float addrspace(1)* noalias %Out,
                                               i32 %N) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %half = lshr i32 %N, 1
  %cmp = icmp slt i32 %tid, %half
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %idxA1 = sext i32 %tid to i64
  %ptrA1 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idxA1
  %valA1 = load float, float addrspace(1)* %ptrA1, align 4
  %idxB1 = add nsw i64 %idxA1, 1
  %ptrB1 = getelementptr inbounds float, float addrspace(1)* %B, i64 %idxB1
  %valB1 = load float, float addrspace(1)* %ptrB1, align 4
  %mul1 = fmul float %valA1, %valB1
  %add1 = fadd float %mul1, 1.500000e+00
  %ptrO1 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idxA1
  store float %add1, float addrspace(1)* %ptrO1, align 4
  br label %if.end

if.else:
  ; Loads B first, then A (opposite order from if.then!)
  %off2 = add nsw i32 %tid, 4
  %idx2 = sext i32 %off2 to i64
  %ptrB2 = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx2
  %valB2 = load float, float addrspace(1)* %ptrB2, align 4
  %idxA2 = add nsw i64 %idx2, 2
  %ptrA2 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idxA2
  %valA2 = load float, float addrspace(1)* %ptrA2, align 4
  %mul2 = fmul float %valB2, %valA2
  %add2 = fadd float %mul2, 2.500000e+00
  %idxO2 = sext i32 %tid to i64
  %ptrO2 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idxO2
  store float %add2, float addrspace(1)* %ptrO2, align 4
  br label %if.end

if.end:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
