; 40-way divergent switch exercises candidate enumeration beyond 32 arms.
; Must not crash, must pass -verify, and must leave the switch intact under the cap.
; CHECK-LABEL: define amdgpu_kernel void @switch_40way_cap(
; CHECK: switch i32
; CHECK: ret void

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @switch_40way_cap(float addrspace(1)* %in, float addrspace(1)* %out) #1 {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %key = urem i32 %tid, 40
  %gep = getelementptr inbounds float, float addrspace(1)* %in, i32 %tid
  %x = load float, float addrspace(1)* %gep, align 4
  switch i32 %key, label %arm.def [
    i32 0, label %arm.0
    i32 1, label %arm.1
    i32 2, label %arm.2
    i32 3, label %arm.3
    i32 4, label %arm.4
    i32 5, label %arm.5
    i32 6, label %arm.6
    i32 7, label %arm.7
    i32 8, label %arm.8
    i32 9, label %arm.9
    i32 10, label %arm.10
    i32 11, label %arm.11
    i32 12, label %arm.12
    i32 13, label %arm.13
    i32 14, label %arm.14
    i32 15, label %arm.15
    i32 16, label %arm.16
    i32 17, label %arm.17
    i32 18, label %arm.18
    i32 19, label %arm.19
    i32 20, label %arm.20
    i32 21, label %arm.21
    i32 22, label %arm.22
    i32 23, label %arm.23
    i32 24, label %arm.24
    i32 25, label %arm.25
    i32 26, label %arm.26
    i32 27, label %arm.27
    i32 28, label %arm.28
    i32 29, label %arm.29
    i32 30, label %arm.30
    i32 31, label %arm.31
    i32 32, label %arm.32
    i32 33, label %arm.33
    i32 34, label %arm.34
    i32 35, label %arm.35
    i32 36, label %arm.36
    i32 37, label %arm.37
    i32 38, label %arm.38
  ]
arm.0:
  %m.0 = fmul float %x, 1.0e+00
  %a.0 = fadd float %m.0, 1.000000e+00
  br label %join
arm.1:
  %m.1 = fmul float %x, 2.0e+00
  %a.1 = fadd float %m.1, 1.000000e+00
  br label %join
arm.2:
  %m.2 = fmul float %x, 3.0e+00
  %a.2 = fadd float %m.2, 1.000000e+00
  br label %join
arm.3:
  %m.3 = fmul float %x, 4.0e+00
  %a.3 = fadd float %m.3, 1.000000e+00
  br label %join
arm.4:
  %m.4 = fmul float %x, 5.0e+00
  %a.4 = fadd float %m.4, 1.000000e+00
  br label %join
arm.5:
  %m.5 = fmul float %x, 6.0e+00
  %a.5 = fadd float %m.5, 1.000000e+00
  br label %join
arm.6:
  %m.6 = fmul float %x, 7.0e+00
  %a.6 = fadd float %m.6, 1.000000e+00
  br label %join
arm.7:
  %m.7 = fmul float %x, 8.0e+00
  %a.7 = fadd float %m.7, 1.000000e+00
  br label %join
arm.8:
  %m.8 = fmul float %x, 9.0e+00
  %a.8 = fadd float %m.8, 1.000000e+00
  br label %join
arm.9:
  %m.9 = fmul float %x, 10.0e+00
  %a.9 = fadd float %m.9, 1.000000e+00
  br label %join
arm.10:
  %m.10 = fmul float %x, 11.0e+00
  %a.10 = fadd float %m.10, 1.000000e+00
  br label %join
arm.11:
  %m.11 = fmul float %x, 12.0e+00
  %a.11 = fadd float %m.11, 1.000000e+00
  br label %join
arm.12:
  %m.12 = fmul float %x, 13.0e+00
  %a.12 = fadd float %m.12, 1.000000e+00
  br label %join
arm.13:
  %m.13 = fmul float %x, 14.0e+00
  %a.13 = fadd float %m.13, 1.000000e+00
  br label %join
arm.14:
  %m.14 = fmul float %x, 15.0e+00
  %a.14 = fadd float %m.14, 1.000000e+00
  br label %join
arm.15:
  %m.15 = fmul float %x, 16.0e+00
  %a.15 = fadd float %m.15, 1.000000e+00
  br label %join
arm.16:
  %m.16 = fmul float %x, 17.0e+00
  %a.16 = fadd float %m.16, 1.000000e+00
  br label %join
arm.17:
  %m.17 = fmul float %x, 18.0e+00
  %a.17 = fadd float %m.17, 1.000000e+00
  br label %join
arm.18:
  %m.18 = fmul float %x, 19.0e+00
  %a.18 = fadd float %m.18, 1.000000e+00
  br label %join
arm.19:
  %m.19 = fmul float %x, 20.0e+00
  %a.19 = fadd float %m.19, 1.000000e+00
  br label %join
arm.20:
  %m.20 = fmul float %x, 21.0e+00
  %a.20 = fadd float %m.20, 1.000000e+00
  br label %join
arm.21:
  %m.21 = fmul float %x, 22.0e+00
  %a.21 = fadd float %m.21, 1.000000e+00
  br label %join
arm.22:
  %m.22 = fmul float %x, 23.0e+00
  %a.22 = fadd float %m.22, 1.000000e+00
  br label %join
arm.23:
  %m.23 = fmul float %x, 24.0e+00
  %a.23 = fadd float %m.23, 1.000000e+00
  br label %join
arm.24:
  %m.24 = fmul float %x, 25.0e+00
  %a.24 = fadd float %m.24, 1.000000e+00
  br label %join
arm.25:
  %m.25 = fmul float %x, 26.0e+00
  %a.25 = fadd float %m.25, 1.000000e+00
  br label %join
arm.26:
  %m.26 = fmul float %x, 27.0e+00
  %a.26 = fadd float %m.26, 1.000000e+00
  br label %join
arm.27:
  %m.27 = fmul float %x, 28.0e+00
  %a.27 = fadd float %m.27, 1.000000e+00
  br label %join
arm.28:
  %m.28 = fmul float %x, 29.0e+00
  %a.28 = fadd float %m.28, 1.000000e+00
  br label %join
arm.29:
  %m.29 = fmul float %x, 30.0e+00
  %a.29 = fadd float %m.29, 1.000000e+00
  br label %join
arm.30:
  %m.30 = fmul float %x, 31.0e+00
  %a.30 = fadd float %m.30, 1.000000e+00
  br label %join
arm.31:
  %m.31 = fmul float %x, 32.0e+00
  %a.31 = fadd float %m.31, 1.000000e+00
  br label %join
arm.32:
  %m.32 = fmul float %x, 33.0e+00
  %a.32 = fadd float %m.32, 1.000000e+00
  br label %join
arm.33:
  %m.33 = fmul float %x, 34.0e+00
  %a.33 = fadd float %m.33, 1.000000e+00
  br label %join
arm.34:
  %m.34 = fmul float %x, 35.0e+00
  %a.34 = fadd float %m.34, 1.000000e+00
  br label %join
arm.35:
  %m.35 = fmul float %x, 36.0e+00
  %a.35 = fadd float %m.35, 1.000000e+00
  br label %join
arm.36:
  %m.36 = fmul float %x, 37.0e+00
  %a.36 = fadd float %m.36, 1.000000e+00
  br label %join
arm.37:
  %m.37 = fmul float %x, 38.0e+00
  %a.37 = fadd float %m.37, 1.000000e+00
  br label %join
arm.38:
  %m.38 = fmul float %x, 39.0e+00
  %a.38 = fadd float %m.38, 1.000000e+00
  br label %join
arm.def:
  %m.def = fmul float %x, 4.000000e+01
  %a.def = fadd float %m.def, 1.000000e+00
  br label %join
join:
  %res = phi float [ %a.0, %arm.0 ], [ %a.1, %arm.1 ], [ %a.2, %arm.2 ], [ %a.3, %arm.3 ], [ %a.4, %arm.4 ], [ %a.5, %arm.5 ], [ %a.6, %arm.6 ], [ %a.7, %arm.7 ], [ %a.8, %arm.8 ], [ %a.9, %arm.9 ], [ %a.10, %arm.10 ], [ %a.11, %arm.11 ], [ %a.12, %arm.12 ], [ %a.13, %arm.13 ], [ %a.14, %arm.14 ], [ %a.15, %arm.15 ], [ %a.16, %arm.16 ], [ %a.17, %arm.17 ], [ %a.18, %arm.18 ], [ %a.19, %arm.19 ], [ %a.20, %arm.20 ], [ %a.21, %arm.21 ], [ %a.22, %arm.22 ], [ %a.23, %arm.23 ], [ %a.24, %arm.24 ], [ %a.25, %arm.25 ], [ %a.26, %arm.26 ], [ %a.27, %arm.27 ], [ %a.28, %arm.28 ], [ %a.29, %arm.29 ], [ %a.30, %arm.30 ], [ %a.31, %arm.31 ], [ %a.32, %arm.32 ], [ %a.33, %arm.33 ], [ %a.34, %arm.34 ], [ %a.35, %arm.35 ], [ %a.36, %arm.36 ], [ %a.37, %arm.37 ], [ %a.38, %arm.38 ], [ %a.def, %arm.def ]
  %ogep = getelementptr inbounds float, float addrspace(1)* %out, i32 %tid
  store float %res, float addrspace(1)* %ogep, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable }
attributes #1 = { nounwind "target-cpu"="gfx906" }
