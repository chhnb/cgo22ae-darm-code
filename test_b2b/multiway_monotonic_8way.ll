; K2-CHECK: *
; Keep the legacy two-branch check below in K2 mode. The unified driver
; can merge the entire mixed-direction ladder into one branch-free body.
; UNIFIED-LABEL: @test_multiway_fp4_8way(
; UNIFIED-NOT: br
; UNIFIED-NOT: call {{.*}}@llvm.copysign.f32
; UNIFIED: %[[Q:[a-zA-Z0-9._]+]] = {{.*}}call float @llvm.copysign.f32
; UNIFIED-NOT: br
; UNIFIED-NOT: call {{.*}}@llvm.copysign.f32
; UNIFIED: store float %[[Q]],
; UNIFIED-NEXT: ret void
; UNIFIED-NEXT: }
; 8-way monotonic ladder grouped via interval DP (eliminates 6 of 8 branches).
; CHECK-LABEL: @test_multiway_fp4_8way(
; CHECK-COUNT-2: br i1
; CHECK: merged.bb
; CHECK: ret void
; Test 11: 8-way monotonic FP4 quantization ladder (modeled on vLLM quant_decide).
; - Original: 7 divergent branches, 8 @llvm.copysign.f32 calls.
; - Historical v6 auto/balanced: 0 branches, 1 @llvm.copysign.f32, depth-3 balanced
;   select tree reusing the exact 7 original fcmp predicates (zero and/or ops).

target triple = "amdgcn-amd-amdhsa"

declare float @llvm.fabs.f32(float) #0
declare float @llvm.copysign.f32(float, float) #0
declare i32 @llvm.amdgcn.workitem.id.x() #0

define protected amdgpu_kernel void @test_multiway_fp4_8way(float addrspace(1)* nocapture readonly %in, float addrspace(1)* nocapture %out, float %scale) {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %idx = zext i32 %tid to i64
  %pin = getelementptr inbounds float, float addrspace(1)* %in, i64 %idx
  %x = load float, float addrspace(1)* %pin, align 4
  %sx = fmul float %x, %scale
  %ax = tail call float @llvm.fabs.f32(float %sx)
  %c0 = fcmp ugt float %ax, 2.500000e-01
  br i1 %c0, label %else0, label %arm0

arm0:
  %q0 = tail call float @llvm.copysign.f32(float 0.000000e+00, float %sx)
  br label %join

else0:
  %c1 = fcmp olt float %ax, 7.500000e-01
  br i1 %c1, label %arm1, label %else1

arm1:
  %q1 = tail call float @llvm.copysign.f32(float 5.000000e-01, float %sx)
  br label %join

else1:
  %c2 = fcmp ugt float %ax, 1.250000e+00
  br i1 %c2, label %else2, label %arm2

arm2:
  %q2 = tail call float @llvm.copysign.f32(float 1.000000e+00, float %sx)
  br label %join

else2:
  %c3 = fcmp olt float %ax, 1.750000e+00
  br i1 %c3, label %arm3, label %else3

arm3:
  %q3 = tail call float @llvm.copysign.f32(float 1.500000e+00, float %sx)
  br label %join

else3:
  %c4 = fcmp ugt float %ax, 2.500000e+00
  br i1 %c4, label %else4, label %arm4

arm4:
  %q4 = tail call float @llvm.copysign.f32(float 2.000000e+00, float %sx)
  br label %join

else4:
  %c5 = fcmp olt float %ax, 3.500000e+00
  br i1 %c5, label %arm5, label %else5

arm5:
  %q5 = tail call float @llvm.copysign.f32(float 3.000000e+00, float %sx)
  br label %join

else5:
  %c6 = fcmp ugt float %ax, 5.000000e+00
  br i1 %c6, label %arm7, label %arm6

arm6:
  %q6 = tail call float @llvm.copysign.f32(float 4.000000e+00, float %sx)
  br label %join

arm7:
  %q7 = tail call float @llvm.copysign.f32(float 6.000000e+00, float %sx)
  br label %join

join:
  %q = phi float [ %q0, %arm0 ], [ %q1, %arm1 ], [ %q2, %arm2 ], [ %q3, %arm3 ], [ %q4, %arm4 ], [ %q5, %arm5 ], [ %q6, %arm6 ], [ %q7, %arm7 ]
  %pout = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %q, float addrspace(1)* %pout, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
