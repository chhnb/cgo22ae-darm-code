; Heterogeneous switch keeps cold arm separate and merges compatible arms.
; CHECK-LABEL: @test_multiway_hetero_switch(
; CHECK: icmp ule i32
; CHECK: switch i32
; CHECK: arm7_cold:
; CHECK: merged.bb
; CHECK: ret void
; Test 12: Heterogeneous 8-way switch demonstrating Cost-Guided Clustering + Early Stop.
; - Cluster A (cases 0, 2, 5, 7): heavy global load + FMA + global store on %A
; - Cluster B (cases 1, 4): heavy global load + sqrt + fdiv + store on %B
; - Outliers (cases 3, default/6): incompatible opaque side-effecting calls
; Expected:
; - balanced (adjacent pairing): 0 merges (all adjacent pairs are mismatched!)
; - auto (Max-Weight Matching + Early Stop): merges {0,2,5,7} -> 1 cluster A,
;   {1,4} -> 1 cluster B, keeps {3} and {default} untouched (8 arms -> 4 clusters)!

target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare float @llvm.sqrt.f32(float) #0
declare void @cold_handler_a(float addrspace(1)*, i32)
declare void @cold_handler_b(float addrspace(1)*, i32)

define protected amdgpu_kernel void @test_multiway_hetero_switch(
    i32 addrspace(1)* nocapture readonly %modes,
    float addrspace(1)* nocapture %A,
    float addrspace(1)* nocapture %B,
    float %w) {
entry:
  %tid = tail call i32 @llvm.amdgcn.workitem.id.x()
  %idx = zext i32 %tid to i64
  %pm = getelementptr inbounds i32, i32 addrspace(1)* %modes, i64 %idx
  %m = load i32, i32 addrspace(1)* %pm, align 4
  switch i32 %m, label %arm7_cold [
    i32 0, label %arm0_A
    i32 1, label %arm1_B
    i32 2, label %arm2_A
    i32 3, label %arm3_cold
    i32 4, label %arm4_B
    i32 5, label %arm5_A
    i32 6, label %arm6_A
  ]

arm0_A:
  %pa0 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %va0 = load float, float addrspace(1)* %pa0, align 4
  %ma0 = fmul float %va0, %w
  %ra0 = fadd float %ma0, 1.000000e+00
  store float %ra0, float addrspace(1)* %pa0, align 4
  br label %join

arm1_B:
  %pb1 = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %vb1 = load float, float addrspace(1)* %pb1, align 4
  %sb1 = tail call float @llvm.sqrt.f32(float %vb1)
  %db1 = fdiv float %sb1, 2.000000e+00
  store float %db1, float addrspace(1)* %pb1, align 4
  br label %join

arm2_A:
  %pa2 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %va2 = load float, float addrspace(1)* %pa2, align 4
  %ma2 = fmul float %va2, %w
  %ra2 = fadd float %ma2, 2.000000e+00
  store float %ra2, float addrspace(1)* %pa2, align 4
  br label %join

arm3_cold:
  call void @cold_handler_a(float addrspace(1)* %A, i32 %tid)
  br label %join

arm4_B:
  %pb4 = getelementptr inbounds float, float addrspace(1)* %B, i64 %idx
  %vb4 = load float, float addrspace(1)* %pb4, align 4
  %sb4 = tail call float @llvm.sqrt.f32(float %vb4)
  %db4 = fdiv float %sb4, 4.000000e+00
  store float %db4, float addrspace(1)* %pb4, align 4
  br label %join

arm5_A:
  %pa5 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %va5 = load float, float addrspace(1)* %pa5, align 4
  %ma5 = fmul float %va5, %w
  %ra5 = fadd float %ma5, 3.000000e+00
  store float %ra5, float addrspace(1)* %pa5, align 4
  br label %join

arm6_A:
  %pa6 = getelementptr inbounds float, float addrspace(1)* %A, i64 %idx
  %va6 = load float, float addrspace(1)* %pa6, align 4
  %ma6 = fmul float %va6, %w
  %ra6 = fadd float %ma6, 4.000000e+00
  store float %ra6, float addrspace(1)* %pa6, align 4
  br label %join

arm7_cold:
  call void @cold_handler_b(float addrspace(1)* %B, i32 %tid)
  br label %join

join:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
