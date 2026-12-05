; CHECK-LABEL: define amdgpu_kernel void @switch_multi_direct_join_phi(
; CHECK: br i1 {{.*}}, label %[[SHARED:b2b.shared]], label %join
; CHECK: [[SHARED]]:
; CHECK: = select i1
; CHECK: br label %join
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @diamond_convergent_and_sdiv(
; CHECK: b2b.then:
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @diamond_speculate_drops_nnan_ninf(
; CHECK-NOT: br i1
; CHECK-COUNT-2: = select i1
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @r2r_shared_dead_not(
; CHECK: merged.bb
; CHECK: ret void
; Case 16: Compiler Soundness & Hardening Edge-Case Tests
; Covers:
;  1) SwitchInst with multiple cases + default all directly targeting JoinBB:
;     must rebind one PHI incoming to Stub and drop duplicate EntryBB entries
;     so -verify passes cleanly.
;  2) Divergent diamond with convergent readnone intrinsic (readfirstlane) and
;     trapping sdiv: must NOT illegally speculate or merge convergent calls or
;     reorder sdiv across memory ops.
;  3) Divergent diamond with speculative `fadd nnan ninf`: must clear `nnan`
;     and `ninf` when speculating across a branch.
;  4) R2R region where two inner branches share a single unwrapped
;     `xor i1 %c, true`: must erase cleanly with zero UAF.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare i32 @llvm.amdgcn.readfirstlane(i32) #1

; 1) Switch with two cases + default all directly targeting JoinBB (3 identical
;    incoming entries from %entry in %join PHI) plus two mergeable leaf arms.
define amdgpu_kernel void @switch_multi_direct_join_phi(float addrspace(1)* noalias %A,
                                                        float addrspace(1)* noalias %B,
                                                        float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %sel = and i32 %tid, 7
  switch i32 %sel, label %join [
    i32 0, label %arm0
    i32 1, label %arm1
    i32 2, label %join
    i32 3, label %join
  ]

arm0:
  %p0 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %v0 = load float, float addrspace(1)* %p0, align 4
  %r0 = fmul float %v0, 2.000000e+00
  %s0 = fadd float %r0, 1.000000e+00
  br label %join

arm1:
  %p1 = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %v1 = load float, float addrspace(1)* %p1, align 4
  %r1 = fmul float %v1, 3.000000e+00
  %s1 = fadd float %r1, 2.000000e+00
  br label %join

join:
  %res = phi float [ %s0, %arm0 ], [ %s1, %arm1 ], [ 0.000000e+00, %entry ], [ 0.000000e+00, %entry ], [ 0.000000e+00, %entry ]
  %po = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %res, float addrspace(1)* %po, align 4
  ret void
}

; 2) Divergent diamond with convergent readnone intrinsic + trapping sdiv
define amdgpu_kernel void @diamond_convergent_and_sdiv(i32 addrspace(1)* noalias %A,
                                                       i32 addrspace(1)* noalias %B,
                                                       i32 addrspace(1)* noalias %Out,
                                                       i32 %div) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %pa = getelementptr inbounds i32, i32 addrspace(1)* %A, i64 %idx
  %va = load i32, i32 addrspace(1)* %pa, align 4
  %rf = call i32 @llvm.amdgcn.readfirstlane(i32 %va)
  %qa = sdiv i32 %rf, %div
  br label %if.end

if.else:
  %pb = getelementptr inbounds i32, i32 addrspace(1)* %B, i64 %idx
  %vb = load i32, i32 addrspace(1)* %pb, align 4
  %qb = add i32 %vb, 7
  br label %if.end

if.end:
  %res = phi i32 [ %qa, %if.then ], [ %qb, %if.else ]
  %po = getelementptr inbounds i32, i32 addrspace(1)* %Out, i64 %idx
  store i32 %res, i32 addrspace(1)* %po, align 4
  ret void
}

; 3) Divergent diamond where unmatched `fadd nnan ninf` is speculated across
;    the branch: nnan and ninf MUST be dropped on the speculated instruction.
define amdgpu_kernel void @diamond_speculate_drops_nnan_ninf(float addrspace(1)* noalias %A,
                                                             float addrspace(1)* noalias %B,
                                                             float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %pa = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %va = load float, float addrspace(1)* %pa, align 4
  %ma = fmul float %va, 2.000000e+00
  %spec_add = fadd nnan ninf float %ma, 5.000000e+00
  br label %if.end

if.else:
  %pb = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %vb = load float, float addrspace(1)* %pb, align 4
  %mb = fmul float %vb, 3.000000e+00
  br label %if.end

if.end:
  %res = phi float [ %spec_add, %if.then ], [ %mb, %if.else ]
  %po = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %res, float addrspace(1)* %po, align 4
  ret void
}

; 4) R2R region where two flipped inner branches share a single negated
;    condition `%shared_neg = xor i1 %inner_cmp, true` (tests DeadUnwrappedConds).
define amdgpu_kernel void @r2r_shared_dead_not(float addrspace(1)* noalias %A,
                                               float addrspace(1)* noalias %B,
                                               float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %outer_bit = and i32 %tid, 1
  %outer_cmp = icmp eq i32 %outer_bit, 0
  %inner_bit = and i32 %tid, 2
  %inner_cmp = icmp eq i32 %inner_bit, 0
  %shared_neg = xor i1 %inner_cmp, true
  br i1 %outer_cmp, label %l.h1, label %r.h1

l.h1:
  %pl1 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %vl1 = load float, float addrspace(1)* %pl1, align 4
  br i1 %inner_cmp, label %l.b1, label %l.h2

l.b1:
  %sl1 = fmul float %vl1, 2.000000e+00
  %plo1 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %sl1, float addrspace(1)* %plo1, align 4
  br label %l.h2

l.h2:
  br i1 %inner_cmp, label %l.b2, label %l.exit

l.b2:
  %sl2 = fadd float %vl1, 1.000000e+00
  %plo2 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %sl2, float addrspace(1)* %plo2, align 4
  br label %l.exit

l.exit:
  br label %merge

r.h1:
  %pr1 = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %vr1 = load float, float addrspace(1)* %pr1, align 4
  br i1 %shared_neg, label %r.h2, label %r.b1

r.b1:
  %sr1 = fmul float %vr1, 3.000000e+00
  %pro1 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %sr1, float addrspace(1)* %pro1, align 4
  br label %r.h2

r.h2:
  br i1 %shared_neg, label %r.exit, label %r.b2

r.b2:
  %sr2 = fadd float %vr1, 4.000000e+00
  %pro2 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %sr2, float addrspace(1)* %pro2, align 4
  br label %r.exit

r.exit:
  br label %merge

merge:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
attributes #1 = { convergent nounwind readnone willreturn }
