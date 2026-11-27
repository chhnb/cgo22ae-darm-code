; Regression test 22:
; Target-aware GPU occupancy profile (GPUOccupancyProfile):
; Two identical kernels with ~62 live-in VGPRs (31 doubles live across the
; divergent diamond) and a marginal B2B merge (+6 VGPRs, 62 -> 68):
;   - On gfx906 (GCN, 256 VGPRs/SIMD): 62 -> 68 drops 4 -> 3 waves/SIMD,
;     so occupancy-aware cost rejects the marginal merge (preserves 2 loads).
;   - On gfx1100 (RDNA3 Wave32, 1536 VGPRs/SIMD): 62 -> 68 stays at max
;     16 waves/SIMD (zero occupancy drop), so the merge commits cleanly (1 load).

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x()

define amdgpu_kernel void @cliff_gfx906(double addrspace(1)* %in, double addrspace(1)* %out) #0 {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %p0 = getelementptr inbounds double, double addrspace(1)* %in, i32 %tid
  %v0 = load double, double addrspace(1)* %p0, align 8
  %v1 = fadd double %v0, 1.0
  %v2 = fadd double %v0, 2.0
  %v3 = fadd double %v0, 3.0
  %v4 = fadd double %v0, 4.0
  %v5 = fadd double %v0, 5.0
  %v6 = fadd double %v0, 6.0
  %v7 = fadd double %v0, 7.0
  %v8 = fadd double %v0, 8.0
  %v9 = fadd double %v0, 9.0
  %v10 = fadd double %v0, 10.0
  %v11 = fadd double %v0, 11.0
  %v12 = fadd double %v0, 12.0
  %v13 = fadd double %v0, 13.0
  %v14 = fadd double %v0, 14.0
  %v15 = fadd double %v0, 15.0
  %v16 = fadd double %v0, 16.0
  %v17 = fadd double %v0, 17.0
  %v18 = fadd double %v0, 18.0
  %v19 = fadd double %v0, 19.0
  %v20 = fadd double %v0, 20.0
  %v21 = fadd double %v0, 21.0
  %v22 = fadd double %v0, 22.0
  %v23 = fadd double %v0, 23.0
  %v24 = fadd double %v0, 24.0
  %v25 = fadd double %v0, 25.0
  %v26 = fadd double %v0, 26.0
  %v27 = fadd double %v0, 27.0
  %v28 = fadd double %v0, 28.0
  %v29 = fadd double %v0, 29.0
  %v30 = fadd double %v0, 30.0
  %cond = fcmp ogt double %v0, 0.0
  br i1 %cond, label %then, label %else

then:
  %t0 = fmul double %v1, %v2
  %t1 = fmul double %v3, %v4
  %t2 = fmul double %v5, %v6
  %t3 = fadd double %t0, %t1
  %t4 = fadd double %t3, %t2
  %idx_t = add i32 %tid, 1
  %pt = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_t
  %lt = load double, double addrspace(1)* %pt, align 8
  %idx_t2 = add i32 %tid, 3
  %pt2 = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_t2
  %lt2 = load double, double addrspace(1)* %pt2, align 8
  %ls_t = fadd double %lt, %lt2
  %rt = fadd double %ls_t, %t4
  br label %merge

else:
  %e0 = fsub double %v7, %v8
  %e1 = fsub double %v9, %v10
  %e2 = fsub double %v11, %v12
  %e3 = fmul double %e0, %e1
  %e4 = fmul double %e3, %e2
  %idx_e = add i32 %tid, 2
  %pe = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_e
  %le = load double, double addrspace(1)* %pe, align 8
  %idx_e2 = add i32 %tid, 4
  %pe2 = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_e2
  %le2 = load double, double addrspace(1)* %pe2, align 8
  %ls_e = fsub double %le, %le2
  %re = fsub double %ls_e, %e4
  br label %merge

merge:
  %phi = phi double [ %rt, %then ], [ %re, %else ]
  %s1 = fadd double %phi, %v1
  %s2 = fadd double %s1, %v2
  %s3 = fadd double %s2, %v3
  %s4 = fadd double %s3, %v4
  %s5 = fadd double %s4, %v5
  %s6 = fadd double %s5, %v6
  %s7 = fadd double %s6, %v7
  %s8 = fadd double %s7, %v8
  %s9 = fadd double %s8, %v9
  %s10 = fadd double %s9, %v10
  %s11 = fadd double %s10, %v11
  %s12 = fadd double %s11, %v12
  %s13 = fadd double %s12, %v13
  %s14 = fadd double %s13, %v14
  %s15 = fadd double %s14, %v15
  %s16 = fadd double %s15, %v16
  %s17 = fadd double %s16, %v17
  %s18 = fadd double %s17, %v18
  %s19 = fadd double %s18, %v19
  %s20 = fadd double %s19, %v20
  %s21 = fadd double %s20, %v21
  %s22 = fadd double %s21, %v22
  %s23 = fadd double %s22, %v23
  %s24 = fadd double %s23, %v24
  %s25 = fadd double %s24, %v25
  %s26 = fadd double %s25, %v26
  %s27 = fadd double %s26, %v27
  %s28 = fadd double %s27, %v28
  %s29 = fadd double %s28, %v29
  %s30 = fadd double %s29, %v30
  %po = getelementptr inbounds double, double addrspace(1)* %out, i32 %tid
  store double %s30, double addrspace(1)* %po, align 8
  ret void
}

define amdgpu_kernel void @cliff_gfx1100(double addrspace(1)* %in, double addrspace(1)* %out) #1 {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %p0 = getelementptr inbounds double, double addrspace(1)* %in, i32 %tid
  %v0 = load double, double addrspace(1)* %p0, align 8
  %v1 = fadd double %v0, 1.0
  %v2 = fadd double %v0, 2.0
  %v3 = fadd double %v0, 3.0
  %v4 = fadd double %v0, 4.0
  %v5 = fadd double %v0, 5.0
  %v6 = fadd double %v0, 6.0
  %v7 = fadd double %v0, 7.0
  %v8 = fadd double %v0, 8.0
  %v9 = fadd double %v0, 9.0
  %v10 = fadd double %v0, 10.0
  %v11 = fadd double %v0, 11.0
  %v12 = fadd double %v0, 12.0
  %v13 = fadd double %v0, 13.0
  %v14 = fadd double %v0, 14.0
  %v15 = fadd double %v0, 15.0
  %v16 = fadd double %v0, 16.0
  %v17 = fadd double %v0, 17.0
  %v18 = fadd double %v0, 18.0
  %v19 = fadd double %v0, 19.0
  %v20 = fadd double %v0, 20.0
  %v21 = fadd double %v0, 21.0
  %v22 = fadd double %v0, 22.0
  %v23 = fadd double %v0, 23.0
  %v24 = fadd double %v0, 24.0
  %v25 = fadd double %v0, 25.0
  %v26 = fadd double %v0, 26.0
  %v27 = fadd double %v0, 27.0
  %v28 = fadd double %v0, 28.0
  %v29 = fadd double %v0, 29.0
  %v30 = fadd double %v0, 30.0
  %cond = fcmp ogt double %v0, 0.0
  br i1 %cond, label %then, label %else

then:
  %t0 = fmul double %v1, %v2
  %t1 = fmul double %v3, %v4
  %t2 = fmul double %v5, %v6
  %t3 = fadd double %t0, %t1
  %t4 = fadd double %t3, %t2
  %idx_t = add i32 %tid, 1
  %pt = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_t
  %lt = load double, double addrspace(1)* %pt, align 8
  %idx_t2 = add i32 %tid, 3
  %pt2 = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_t2
  %lt2 = load double, double addrspace(1)* %pt2, align 8
  %ls_t = fadd double %lt, %lt2
  %rt = fadd double %ls_t, %t4
  br label %merge

else:
  %e0 = fsub double %v7, %v8
  %e1 = fsub double %v9, %v10
  %e2 = fsub double %v11, %v12
  %e3 = fmul double %e0, %e1
  %e4 = fmul double %e3, %e2
  %idx_e = add i32 %tid, 2
  %pe = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_e
  %le = load double, double addrspace(1)* %pe, align 8
  %idx_e2 = add i32 %tid, 4
  %pe2 = getelementptr inbounds double, double addrspace(1)* %in, i32 %idx_e2
  %le2 = load double, double addrspace(1)* %pe2, align 8
  %ls_e = fsub double %le, %le2
  %re = fsub double %ls_e, %e4
  br label %merge

merge:
  %phi = phi double [ %rt, %then ], [ %re, %else ]
  %s1 = fadd double %phi, %v1
  %s2 = fadd double %s1, %v2
  %s3 = fadd double %s2, %v3
  %s4 = fadd double %s3, %v4
  %s5 = fadd double %s4, %v5
  %s6 = fadd double %s5, %v6
  %s7 = fadd double %s6, %v7
  %s8 = fadd double %s7, %v8
  %s9 = fadd double %s8, %v9
  %s10 = fadd double %s9, %v10
  %s11 = fadd double %s10, %v11
  %s12 = fadd double %s11, %v12
  %s13 = fadd double %s12, %v13
  %s14 = fadd double %s13, %v14
  %s15 = fadd double %s14, %v15
  %s16 = fadd double %s15, %v16
  %s17 = fadd double %s16, %v17
  %s18 = fadd double %s17, %v18
  %s19 = fadd double %s18, %v19
  %s20 = fadd double %s19, %v20
  %s21 = fadd double %s20, %v21
  %s22 = fadd double %s21, %v22
  %s23 = fadd double %s22, %v23
  %s24 = fadd double %s23, %v24
  %s25 = fadd double %s24, %v25
  %s26 = fadd double %s25, %v26
  %s27 = fadd double %s26, %v27
  %s28 = fadd double %s27, %v28
  %s29 = fadd double %s28, %v29
  %s30 = fadd double %s29, %v30
  %po = getelementptr inbounds double, double addrspace(1)* %out, i32 %tid
  store double %s30, double addrspace(1)* %po, align 8
  ret void
}

attributes #0 = { "target-cpu"="gfx906" }
attributes #1 = { "target-cpu"="gfx1100" }
