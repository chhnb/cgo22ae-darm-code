; Case 13: AMDGPU 128-VGPR Occupancy Cliff Guard (2 waves/SIMD -> 1 wave/SIMD)
; ~60 live-across FP64 values (~120 VGPRs) sit right below gfx906's 128-VGPR cliff.
; Merging a marginal divergent diamond with disjoint FP64 operands adds selects and
; live temporaries that cross 128 VGPRs (halving occupancy from 2 -> 1 wave/SIMD).
; DARM-SW blindly merges and crosses the cliff; occupancy-aware DDG-B2B rejects it.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @occupancy_cliff_guard(double addrspace(1)* noalias %In,
                                                 double addrspace(1)* noalias %Out) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %base = mul nsw i64 %idx, 64

  ; Load 58 live-across FP64 values (116 VGPRs live across the divergent diamond)
  %p0  = getelementptr inbounds double, double addrspace(1)* %In, i64 %base
  %v0  = load double, double addrspace(1)* %p0, align 8
  %p1  = getelementptr inbounds double, double addrspace(1)* %p0, i64 1
  %v1  = load double, double addrspace(1)* %p1, align 8
  %p2  = getelementptr inbounds double, double addrspace(1)* %p0, i64 2
  %v2  = load double, double addrspace(1)* %p2, align 8
  %p3  = getelementptr inbounds double, double addrspace(1)* %p0, i64 3
  %v3  = load double, double addrspace(1)* %p3, align 8
  %p4  = getelementptr inbounds double, double addrspace(1)* %p0, i64 4
  %v4  = load double, double addrspace(1)* %p4, align 8
  %p5  = getelementptr inbounds double, double addrspace(1)* %p0, i64 5
  %v5  = load double, double addrspace(1)* %p5, align 8
  %p6  = getelementptr inbounds double, double addrspace(1)* %p0, i64 6
  %v6  = load double, double addrspace(1)* %p6, align 8
  %p7  = getelementptr inbounds double, double addrspace(1)* %p0, i64 7
  %v7  = load double, double addrspace(1)* %p7, align 8
  %p8  = getelementptr inbounds double, double addrspace(1)* %p0, i64 8
  %v8  = load double, double addrspace(1)* %p8, align 8
  %p9  = getelementptr inbounds double, double addrspace(1)* %p0, i64 9
  %v9  = load double, double addrspace(1)* %p9, align 8
  %p10 = getelementptr inbounds double, double addrspace(1)* %p0, i64 10
  %v10 = load double, double addrspace(1)* %p10, align 8
  %p11 = getelementptr inbounds double, double addrspace(1)* %p0, i64 11
  %v11 = load double, double addrspace(1)* %p11, align 8
  %p12 = getelementptr inbounds double, double addrspace(1)* %p0, i64 12
  %v12 = load double, double addrspace(1)* %p12, align 8
  %p13 = getelementptr inbounds double, double addrspace(1)* %p0, i64 13
  %v13 = load double, double addrspace(1)* %p13, align 8
  %p14 = getelementptr inbounds double, double addrspace(1)* %p0, i64 14
  %v14 = load double, double addrspace(1)* %p14, align 8
  %p15 = getelementptr inbounds double, double addrspace(1)* %p0, i64 15
  %v15 = load double, double addrspace(1)* %p15, align 8
  %p16 = getelementptr inbounds double, double addrspace(1)* %p0, i64 16
  %v16 = load double, double addrspace(1)* %p16, align 8
  %p17 = getelementptr inbounds double, double addrspace(1)* %p0, i64 17
  %v17 = load double, double addrspace(1)* %p17, align 8
  %p18 = getelementptr inbounds double, double addrspace(1)* %p0, i64 18
  %v18 = load double, double addrspace(1)* %p18, align 8
  %p19 = getelementptr inbounds double, double addrspace(1)* %p0, i64 19
  %v19 = load double, double addrspace(1)* %p19, align 8
  %p20 = getelementptr inbounds double, double addrspace(1)* %p0, i64 20
  %v20 = load double, double addrspace(1)* %p20, align 8
  %p21 = getelementptr inbounds double, double addrspace(1)* %p0, i64 21
  %v21 = load double, double addrspace(1)* %p21, align 8
  %p22 = getelementptr inbounds double, double addrspace(1)* %p0, i64 22
  %v22 = load double, double addrspace(1)* %p22, align 8
  %p23 = getelementptr inbounds double, double addrspace(1)* %p0, i64 23
  %v23 = load double, double addrspace(1)* %p23, align 8
  %p24 = getelementptr inbounds double, double addrspace(1)* %p0, i64 24
  %v24 = load double, double addrspace(1)* %p24, align 8
  %p25 = getelementptr inbounds double, double addrspace(1)* %p0, i64 25
  %v25 = load double, double addrspace(1)* %p25, align 8
  %p26 = getelementptr inbounds double, double addrspace(1)* %p0, i64 26
  %v26 = load double, double addrspace(1)* %p26, align 8
  %p27 = getelementptr inbounds double, double addrspace(1)* %p0, i64 27
  %v27 = load double, double addrspace(1)* %p27, align 8
  %p28 = getelementptr inbounds double, double addrspace(1)* %p0, i64 28
  %v28 = load double, double addrspace(1)* %p28, align 8
  %p29 = getelementptr inbounds double, double addrspace(1)* %p0, i64 29
  %v29 = load double, double addrspace(1)* %p29, align 8
  %p30 = getelementptr inbounds double, double addrspace(1)* %p0, i64 30
  %v30 = load double, double addrspace(1)* %p30, align 8
  %p31 = getelementptr inbounds double, double addrspace(1)* %p0, i64 31
  %v31 = load double, double addrspace(1)* %p31, align 8
  %p32 = getelementptr inbounds double, double addrspace(1)* %p0, i64 32
  %v32 = load double, double addrspace(1)* %p32, align 8
  %p33 = getelementptr inbounds double, double addrspace(1)* %p0, i64 33
  %v33 = load double, double addrspace(1)* %p33, align 8
  %p34 = getelementptr inbounds double, double addrspace(1)* %p0, i64 34
  %v34 = load double, double addrspace(1)* %p34, align 8
  %p35 = getelementptr inbounds double, double addrspace(1)* %p0, i64 35
  %v35 = load double, double addrspace(1)* %p35, align 8
  %p36 = getelementptr inbounds double, double addrspace(1)* %p0, i64 36
  %v36 = load double, double addrspace(1)* %p36, align 8
  %p37 = getelementptr inbounds double, double addrspace(1)* %p0, i64 37
  %v37 = load double, double addrspace(1)* %p37, align 8
  %p38 = getelementptr inbounds double, double addrspace(1)* %p0, i64 38
  %v38 = load double, double addrspace(1)* %p38, align 8
  %p39 = getelementptr inbounds double, double addrspace(1)* %p0, i64 39
  %v39 = load double, double addrspace(1)* %p39, align 8
  %p40 = getelementptr inbounds double, double addrspace(1)* %p0, i64 40
  %v40 = load double, double addrspace(1)* %p40, align 8
  %p41 = getelementptr inbounds double, double addrspace(1)* %p0, i64 41
  %v41 = load double, double addrspace(1)* %p41, align 8
  %p42 = getelementptr inbounds double, double addrspace(1)* %p0, i64 42
  %v42 = load double, double addrspace(1)* %p42, align 8
  %p43 = getelementptr inbounds double, double addrspace(1)* %p0, i64 43
  %v43 = load double, double addrspace(1)* %p43, align 8
  %p44 = getelementptr inbounds double, double addrspace(1)* %p0, i64 44
  %v44 = load double, double addrspace(1)* %p44, align 8
  %p45 = getelementptr inbounds double, double addrspace(1)* %p0, i64 45
  %v45 = load double, double addrspace(1)* %p45, align 8
  %p46 = getelementptr inbounds double, double addrspace(1)* %p0, i64 46
  %v46 = load double, double addrspace(1)* %p46, align 8
  %p47 = getelementptr inbounds double, double addrspace(1)* %p0, i64 47
  %v47 = load double, double addrspace(1)* %p47, align 8
  %p48 = getelementptr inbounds double, double addrspace(1)* %p0, i64 48
  %v48 = load double, double addrspace(1)* %p48, align 8
  %p49 = getelementptr inbounds double, double addrspace(1)* %p0, i64 49
  %v49 = load double, double addrspace(1)* %p49, align 8
  %p50 = getelementptr inbounds double, double addrspace(1)* %p0, i64 50
  %v50 = load double, double addrspace(1)* %p50, align 8
  %p51 = getelementptr inbounds double, double addrspace(1)* %p0, i64 51
  %v51 = load double, double addrspace(1)* %p51, align 8
  %p52 = getelementptr inbounds double, double addrspace(1)* %p0, i64 52
  %v52 = load double, double addrspace(1)* %p52, align 8
  %p53 = getelementptr inbounds double, double addrspace(1)* %p0, i64 53
  %v53 = load double, double addrspace(1)* %p53, align 8
  %p54 = getelementptr inbounds double, double addrspace(1)* %p0, i64 54
  %v54 = load double, double addrspace(1)* %p54, align 8
  %p55 = getelementptr inbounds double, double addrspace(1)* %p0, i64 55
  %v55 = load double, double addrspace(1)* %p55, align 8

  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %l0 = fmul double %v0, %v1
  %l1 = fmul double %v2, %v3
  %l2 = fmul double %v4, %v5
  %l3 = fadd double %l0, %l1
  %l4 = fadd double %l1, %l2
  %l5 = fsub double %l3, %l4
  %l6 = fmul double %l5, %v6
  %l7 = fadd double %l6, %v7
  br label %if.end

if.else:
  %r0 = fmul double %v8, %v9
  %r1 = fmul double %v10, %v11
  %r2 = fmul double %v12, %v13
  %r3 = fadd double %r0, %r1
  %r4 = fadd double %r1, %r2
  %r5 = fsub double %r3, %r4
  %r6 = fmul double %r5, %v14
  %r7 = fadd double %r6, %v15
  br label %if.end

if.end:
  %res = phi double [ %l7, %if.then ], [ %r7, %if.else ]
  %res2 = phi double [ %l3, %if.then ], [ %r3, %if.else ]
  %res3 = phi double [ %l4, %if.then ], [ %r4, %if.else ]
  ; Use all 56 loaded values after the diamond so they remain live across it
  %s0  = fadd double %res, %res2
  %s1  = fadd double %s0, %res3
  %s2  = fadd double %s1, %v0
  %s3  = fadd double %s2, %v1
  %s4  = fadd double %s3, %v2
  %s5  = fadd double %s4, %v3
  %s6  = fadd double %s5, %v4
  %s7  = fadd double %s6, %v5
  %s8  = fadd double %s7, %v6
  %s9  = fadd double %s8, %v7
  %s10 = fadd double %s9, %v8
  %s11 = fadd double %s10, %v9
  %s12 = fadd double %s11, %v10
  %s13 = fadd double %s12, %v11
  %s14 = fadd double %s13, %v12
  %s15 = fadd double %s14, %v13
  %s16 = fadd double %s15, %v14
  %s17 = fadd double %s16, %v15
  %s18 = fadd double %s17, %v16
  %s19 = fadd double %s18, %v17
  %s20 = fadd double %s19, %v18
  %s21 = fadd double %s20, %v19
  %s22 = fadd double %s21, %v20
  %s23 = fadd double %s22, %v21
  %s24 = fadd double %s23, %v22
  %s25 = fadd double %s24, %v23
  %s26 = fadd double %s25, %v24
  %s27 = fadd double %s26, %v25
  %s28 = fadd double %s27, %v26
  %s29 = fadd double %s28, %v27
  %s30 = fadd double %s29, %v28
  %s31 = fadd double %s30, %v29
  %s32 = fadd double %s31, %v30
  %s33 = fadd double %s32, %v31
  %s34 = fadd double %s33, %v32
  %s35 = fadd double %s34, %v33
  %s36 = fadd double %s35, %v34
  %s37 = fadd double %s36, %v35
  %s38 = fadd double %s37, %v36
  %s39 = fadd double %s38, %v37
  %s40 = fadd double %s39, %v38
  %s41 = fadd double %s40, %v39
  %s42 = fadd double %s41, %v40
  %s43 = fadd double %s42, %v41
  %s44 = fadd double %s43, %v42
  %s45 = fadd double %s44, %v43
  %s46 = fadd double %s45, %v44
  %s47 = fadd double %s46, %v45
  %s48 = fadd double %s47, %v46
  %s49 = fadd double %s48, %v47
  %s50 = fadd double %s49, %v48
  %s51 = fadd double %s50, %v49
  %s52 = fadd double %s51, %v50
  %s53 = fadd double %s52, %v51
  %s54 = fadd double %s53, %v52
  %s55 = fadd double %s54, %v53
  %s56 = fadd double %s55, %v54
  %s57 = fadd double %s56, %v55

  %po = getelementptr inbounds double, double addrspace(1)* %Out, i64 %idx
  store double %s57, double addrspace(1)* %po, align 8
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
