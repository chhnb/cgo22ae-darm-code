; CHECK-LABEL: define amdgpu_kernel void @test_no_shadowing_and_fp64_div(
; CHECK-NOT: br i1
; CHECK: = select i1
; CHECK: = fdiv double
; CHECK: store double
; CHECK: ret void
; Regression test 21:
; 1. Scheduler eligibility vs priority separation: an ineligible i1 comparison
;    (RegBias = 0, ImmediateNet <= 0) must never shadow a profitable VGPR-producing
;    double arithmetic pair (NetRegDelta > 0) and cause spurious 2-way splits.
; 2. 64-bit FP64 fdiv cost model & FP64 pure speculation: merging expensive
;    divergent double divisions with a single unmatched pure double fadd must
;    succeed cleanly without emitting a spurious 1-way branch split for the fadd.

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x()

define amdgpu_kernel void @test_no_shadowing_and_fp64_div(double addrspace(1)* %inA, double addrspace(1)* %inB, double addrspace(1)* %inC, double addrspace(1)* %inD, double addrspace(1)* %out) {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %pa = getelementptr inbounds double, double addrspace(1)* %inA, i32 %tid
  %pb = getelementptr inbounds double, double addrspace(1)* %inB, i32 %tid
  %pc = getelementptr inbounds double, double addrspace(1)* %inC, i32 %tid
  %pd = getelementptr inbounds double, double addrspace(1)* %inD, i32 %tid
  %a = load double, double addrspace(1)* %pa, align 8
  %b = load double, double addrspace(1)* %pb, align 8
  %c = load double, double addrspace(1)* %pc, align 8
  %d = load double, double addrspace(1)* %pd, align 8
  %cond = fcmp ogt double %a, %b
  br i1 %cond, label %then, label %else

then:
  %t0 = fadd double %a, %b
  %t1 = fdiv double %t0, %c
  %t2 = fmul double %t1, %a
  %t3 = fadd double %t2, %t1
  %t4 = fsub double %t3, %t2
  %t5 = fdiv double %t4, %d
  %cmp_t = fcmp ogt double %a, 0.0
  %res_t = select i1 %cmp_t, double %t5, double %t3
  br label %merge

else:
  %e1 = fdiv double %b, %d
  %e2 = fmul double %e1, %b
  %e3 = fadd double %e2, %e1
  %e4 = fsub double %e3, %e2
  %e5 = fdiv double %e4, %c
  %cmp_e = fcmp ogt double %b, 1.0
  %res_e = select i1 %cmp_e, double %e5, double %e3
  br label %merge

merge:
  %phi = phi double [ %res_t, %then ], [ %res_e, %else ]
  %gep = getelementptr inbounds double, double addrspace(1)* %out, i32 %tid
  store double %phi, double addrspace(1)* %gep, align 8
  ret void
}
