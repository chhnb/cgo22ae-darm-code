; Case 15: Hot-Loop Cold-Path Occupancy Protection
; The kernel has a compact hot loop (LoopDepth==1, ~32 live VGPRs -> 8 waves/SIMD)
; containing a high-value divergent diamond, preceded by a cold prologue diamond
; (LoopDepth==0) with many live FP64 operands whose merge would drop occupancy
; below the hot loop's tier. Occupancy-aware DDG protects the cold prologue
; while still merging the hot loop diamond.
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @cold_prologue_hot_loop_guard(double addrspace(1)* noalias %In,
                                                        float addrspace(1)* noalias %A,
                                                        float addrspace(1)* noalias %B,
                                                        float addrspace(1)* noalias %Out,
                                                        i32 %N) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %idx = sext i32 %tid to i64
  %base = mul nsw i64 %idx, 32

  ; 16 live FP64 values (32 VGPRs) live across the cold prologue diamond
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

  %cold_bit = and i32 %tid, 1
  %cold_cmp = icmp eq i32 %cold_bit, 0
  br i1 %cold_cmp, label %cold.then, label %cold.else

cold.then:
  %cl0 = fmul double %v0, %v1
  %cl1 = fmul double %v2, %v3
  %cl2 = fmul double %v4, %v5
  %cl3 = fadd double %cl0, %cl1
  %cl4 = fadd double %cl1, %cl2
  %cl5 = fsub double %cl3, %cl4
  %cl6 = fmul double %cl5, %v6
  %cl7 = fadd double %cl6, %v7
  br label %cold.join

cold.else:
  %cr0 = fmul double %v8, %v9
  %cr1 = fmul double %v10, %v11
  %cr2 = fmul double %v12, %v13
  %cr3 = fadd double %cr0, %cr1
  %cr4 = fadd double %cr1, %cr2
  %cr5 = fsub double %cr3, %cr4
  %cr6 = fmul double %cr5, %v14
  %cr7 = fadd double %cr6, %v15
  br label %cold.join

cold.join:
  %cold_res = phi double [ %cl7, %cold.then ], [ %cr7, %cold.else ]
  %cold_r2  = phi double [ %cl3, %cold.then ], [ %cr3, %cold.else ]
  %cold_r3  = phi double [ %cl4, %cold.then ], [ %cr4, %cold.else ]
  %d0 = fadd double %cold_res, %cold_r2
  %d1 = fadd double %d0, %cold_r3
  %d2 = fadd double %d1, %v0
  %d3 = fadd double %d2, %v1
  %d4 = fadd double %d3, %v2
  %d5 = fadd double %d4, %v3
  %d6 = fadd double %d5, %v4
  %d7 = fadd double %d6, %v5
  %d8 = fadd double %d7, %v6
  %d9 = fadd double %d8, %v7
  %d10 = fadd double %d9, %v8
  %d11 = fadd double %d10, %v9
  %d12 = fadd double %d11, %v10
  %d13 = fadd double %d12, %v11
  %d14 = fadd double %d13, %v12
  %d15 = fadd double %d14, %v13
  %d16 = fadd double %d15, %v14
  %d17 = fadd double %d16, %v15
  %init_acc = fptrunc double %d17 to float
  br label %loop.header

; Hot loop (LoopDepth == 1) with lean VGPR footprint and high-value VMEM diamond
loop.header:
  %i = phi i32 [ 0, %cold.join ], [ %i.next, %loop.latch ]
  %acc = phi float [ %init_acc, %cold.join ], [ %acc.next, %loop.latch ]
  %off = add i32 %tid, %i
  %off64 = sext i32 %off to i64
  %lbit = and i32 %off, 1
  %lcmp = icmp eq i32 %lbit, 0
  br i1 %lcmp, label %loop.then, label %loop.else

loop.then:
  %la = getelementptr inbounds float, float addrspace(1)* %A, i64 %off64
  %va = load float, float addrspace(1)* %la, align 4
  %ma = fmul float %va, 1.500000e+00
  %sa = fadd float %acc, %ma
  br label %loop.latch

loop.else:
  %lb = getelementptr inbounds float, float addrspace(1)* %B, i64 %off64
  %vb = load float, float addrspace(1)* %lb, align 4
  %mb = fmul float %vb, 2.500000e+00
  %sb = fadd float %acc, %mb
  br label %loop.latch

loop.latch:
  %acc.next = phi float [ %sa, %loop.then ], [ %sb, %loop.else ]
  %i.next = add nuw nsw i32 %i, 1
  %done = icmp eq i32 %i.next, %N
  br i1 %done, label %exit, label %loop.header

exit:
  %po = getelementptr inbounds float, float addrspace(1)* %Out, i64 %idx
  store float %acc.next, float addrspace(1)* %po, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
