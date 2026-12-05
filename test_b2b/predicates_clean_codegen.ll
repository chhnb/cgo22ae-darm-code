; CHECK-LABEL: define amdgpu_kernel void @diamond_negated_cond(
; CHECK-NOT: br i1
; CHECK-COUNT-2: = select i1
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @ladder_4way_prefix_or(
; CHECK: %m = and i32 %tid, 3
; CHECK-NEXT: %c0 = icmp eq i32 %m, 0
; CHECK-NEXT: %[[C1:[0-9]+]] = icmp eq i32 %m, 1
; CHECK-NEXT: %[[AB:[a-zA-Z0-9.]+]] = select i1 %c0, i1 true, i1 %[[C1]]
; CHECK-NEXT: %[[C2:[0-9]+]] = icmp eq i32 %m, 2
; CHECK-NEXT: %[[AC:[0-9]+]] = select i1 %c0, i1 true, i1 %[[C2]]
; CHECK-NEXT: %[[ANY:[a-zA-Z0-9.]+]] = select i1 %[[AB]], i1 true, i1 %[[AC]]
; CHECK-NEXT: br i1 %[[ANY]], label %[[SHARED:merged.bb[0-9]+]], label %[[JOIN:merged.bb[0-9]+]]
; CHECK: [[SHARED]]: {{.*}}preds = %entry
; CHECK-NEXT: %[[ADDR_AB:[0-9]+]] = select i1 %c0, float addrspace(1)* %A, float addrspace(1)* %B
; CHECK-NEXT: %[[ADDR:[a-zA-Z0-9.]+]] = select i1 %[[AB]], float addrspace(1)* %[[ADDR_AB]], float addrspace(1)* %C
; CHECK-NEXT: %[[PTR:[0-9]+]] = getelementptr inbounds float, float addrspace(1)* %[[ADDR]], i64 %idx
; CHECK-NEXT: %[[LOAD:[0-9]+]] = load float, float addrspace(1)* %[[PTR]], align 4
; CHECK-NOT: load
; CHECK-NOT: br i1
; CHECK: br label %[[JOIN]]
; CHECK: [[JOIN]]: {{.*}}preds = %entry, %[[SHARED]]
; CHECK-NEXT: %{{[0-9]+}} = phi float [ undef, %entry ], [ {{.*}}, %[[SHARED]] ]
; CHECK-NEXT: %{{[0-9]+}} = phi float [ undef, %entry ], [ {{.*}}, %[[SHARED]] ]
; CHECK-NEXT: %{{[0-9]+}} = phi float [ 0.000000e+00, %entry ], [ {{.*}}, %[[SHARED]] ]
; CHECK-NOT: load
; CHECK-NOT: br
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @r2r_flipped_negated_cond(
; CHECK: merged.bb
; CHECK: ret void
; Case 14: Clean IR CodeGen Canonicalization Tests
; Covers:
;  1) Divergent diamond with negated condition (`xor i1 %cmp, true`):
;     must emit `select %cmp, R, L` with ZERO `select(xor(...))` and ZERO dead `xor`.
;  2) 4-way non-monotonic prefix ladder (`if c0 ... else if c1 ... else if c2 ... else`):
;     must combine the three prefix tests and branch to the merged block once.
;  3) Flipped-branch R2R with negated inner condition:
;     must unwrap double negation instead of emitting `xor(xor(c, true), true)`.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

; 1) Canonical diamond with negated branch condition
define amdgpu_kernel void @diamond_negated_cond(float addrspace(1)* noalias %A,
                                                float addrspace(1)* noalias %B,
                                                float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  %neg = xor i1 %cmp, true
  br i1 %neg, label %if.then, label %if.else

if.then:
  %pa = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %va = load float, float addrspace(1)* %pa, align 4
  %ma = fmul float %va, 2.500000e+00
  %aa = fadd float %ma, 1.000000e+00
  br label %if.end

if.else:
  %pb = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %vb = load float, float addrspace(1)* %pb, align 4
  %mb = fmul float %vb, 3.500000e+00
  %ab = fadd float %mb, 4.000000e+00
  br label %if.end

if.end:
  %res = phi float [ %aa, %if.then ], [ %ab, %if.else ]
  %po = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %res, float addrspace(1)* %po, align 4
  ret void
}

; 2) 4-way non-monotonic prefix ladder (3 similar arms + 1 fallback arm)
define amdgpu_kernel void @ladder_4way_prefix_or(float addrspace(1)* noalias %A,
                                                 float addrspace(1)* noalias %B,
                                                 float addrspace(1)* noalias %C,
                                                 float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %m = and i32 %tid, 3
  %c0 = icmp eq i32 %m, 0
  br i1 %c0, label %arm0, label %disp1

disp1:
  %c1 = icmp eq i32 %m, 1
  br i1 %c1, label %arm1, label %disp2

disp2:
  %c2 = icmp eq i32 %m, 2
  br i1 %c2, label %arm2, label %join

arm0:
  %p0 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %v0 = load float, float addrspace(1)* %p0, align 4
  %r0 = fmul float %v0, 1.500000e+00
  %s0 = fadd float %r0, 1.000000e+00
  br label %join

arm1:
  %p1 = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %v1 = load float, float addrspace(1)* %p1, align 4
  %r1 = fmul float %v1, 2.500000e+00
  %s1 = fadd float %r1, 2.000000e+00
  br label %join

arm2:
  %p2 = getelementptr inbounds float, float addrspace(1)* %C, i64 %idx
  %v2 = load float, float addrspace(1)* %p2, align 4
  %r2 = fmul float %v2, 3.500000e+00
  %s2 = fadd float %r2, 3.000000e+00
  br label %join

join:
  %res = phi float [ %s0, %arm0 ], [ %s1, %arm1 ], [ %s2, %arm2 ], [ 0.000000e+00, %disp2 ]
  %po = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %res, float addrspace(1)* %po, align 4
  ret void
}

; 3) Flipped-branch R2R with negated inner condition on right side
define amdgpu_kernel void @r2r_flipped_negated_cond(float addrspace(1)* noalias %A,
                                                    float addrspace(1)* noalias %B,
                                                    float addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %outer_bit = and i32 %tid, 1
  %outer_cmp = icmp eq i32 %outer_bit, 0
  %inner_bit = and i32 %tid, 2
  %inner_cmp = icmp eq i32 %inner_bit, 0
  br i1 %outer_cmp, label %left.head, label %right.head

left.head:
  %pl = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %vl = load float, float addrspace(1)* %pl, align 4
  br i1 %inner_cmp, label %left.hot, label %left.exit

left.hot:
  %sl = fmul float %vl, 2.000000e+00
  %plo = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %sl, float addrspace(1)* %plo, align 4
  br label %left.exit

left.exit:
  br label %merge

right.head:
  %pr = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %vr = load float, float addrspace(1)* %pr, align 4
  %neg_inner = xor i1 %inner_cmp, true
  ; Flipped successor orientation with already-negated condition!
  br i1 %neg_inner, label %right.exit, label %right.hot

right.hot:
  %sr = fmul float %vr, 3.000000e+00
  %pro = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %sr, float addrspace(1)* %pro, align 4
  br label %right.exit

right.exit:
  br label %merge

merge:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
