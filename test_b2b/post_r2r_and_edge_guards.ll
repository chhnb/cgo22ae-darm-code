; CHECK-LABEL: define amdgpu_kernel void @test_opaque_tail_backedge_guard(
; Backedge-guarded opaque tail must not merge (0 selects).
; CHECK-NOT: = select i1
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @test_cold_switch_in_loop_kernel(
; CHECK: br i1 {{.*}}, label %[[INNER:merged.bb[0-9]*]], label %sw.join
; CHECK-DAG: ret void
; CHECK-DAG: [[INNER]]:
; CHECK: = select i1
; CHECK-LABEL: define amdgpu_kernel void @test_post_r2r_nested_switch(
; CHECK: br i1 {{.*}}, label %{{merged.bb[0-9]*}}, label %{{merged.bb[0-9]*}}
; CHECK-DAG: = select i1
; CHECK-DAG: ret void
; Test 20: Regression coverage for recent CFMelder hardening & post-R2R passes:
;   1) tryMeldOpaqueTailElseIfPair backedge guard (TailBB == B0 must not break dominance)
;   2) MultiWayMelder single-block SwitchInst in a kernel containing a separate loop
;   3) Post-R2R MultiWayMelder folding newly unified inner switches after R2R

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare float @llvm.sqrt.f32(float) #0

; 1) Loop header B0 with B1's TailBB == B0 (backedge!).
;    tryMeldOpaqueTailElseIfPair must safely reject this pattern and produce valid IR.
define amdgpu_kernel void @test_opaque_tail_backedge_guard(float addrspace(1)* nocapture readonly %in,
                                                           float addrspace(1)* nocapture %out,
                                                           i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %inb = icmp ult i32 %tid, %n
  br i1 %inb, label %b0, label %exit

b0:
  %iter = phi i32 [ 0, %entry ], [ %next, %b1 ]
  %acc = phi float [ 1.000000e+00, %entry ], [ %acc.next, %b1 ]
  %idx = zext i32 %tid to i64
  %p = getelementptr inbounds float, float addrspace(1)* %in, i64 %idx
  %x = load float, float addrspace(1)* %p, align 4
  %c0 = fcmp ogt float %acc, %x
  br i1 %c0, label %arm0, label %b1

arm0:
  %a0 = fmul float %acc, %x
  %a1 = call float @llvm.sqrt.f32(float %a0)
  %a2 = fadd float %a1, %x
  %a3 = fmul float %a2, 2.000000e+00
  %a4 = fadd float %a3, 1.000000e+00
  br label %join

b1:
  %next = add i32 %iter, 1
  %acc.next = fadd float %acc, 0.500000e+00
  %c1 = icmp sgt i32 %next, 8
  br i1 %c1, label %arm1, label %b0

arm1:
  %r0 = fmul float %acc.next, %x
  %r1 = call float @llvm.sqrt.f32(float %r0)
  %r2 = fadd float %r1, %x
  %r3 = fmul float %r2, 3.000000e+00
  %r4 = fadd float %r3, 2.000000e+00
  br label %join

join:
  %res = phi float [ %a4, %arm0 ], [ %r4, %arm1 ]
  %pout = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %res, float addrspace(1)* %pout, align 4
  br label %exit

exit:
  ret void
}

; 2) Divergent 5-arm SwitchInst at LoopDepth==0 in a kernel that also has a small
;    auxiliary loop. MultiWayMelder should NOT falsely reject the SwitchInst as
;    cold-path VGPR bloat (SwitchInst hoists 0 VGPRs).
define amdgpu_kernel void @test_cold_switch_in_loop_kernel(float addrspace(1)* nocapture readonly %in,
                                                           i32 addrspace(1)* nocapture readonly %keys,
                                                           float addrspace(1)* nocapture %out,
                                                           i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %inb = icmp ult i32 %tid, %n
  br i1 %inb, label %aux.check, label %exit

aux.check:
  %idx = zext i32 %tid to i64
  %p = getelementptr inbounds float, float addrspace(1)* %in, i64 %idx
  %x = load float, float addrspace(1)* %p, align 4
  %need.loop = fcmp olt float %x, 0.000000e+00
  br i1 %need.loop, label %aux.loop, label %sw.head

aux.loop:
  %li = phi i32 [ 0, %aux.check ], [ %li.next, %aux.loop ]
  %lacc = phi float [ %x, %aux.check ], [ %lacc.next, %aux.loop ]
  %lacc.next = fadd float %lacc, 1.000000e+00
  %li.next = add i32 %li, 1
  %lcond = icmp slt i32 %li.next, 4
  br i1 %lcond, label %aux.loop, label %sw.head

sw.head:
  %xv = phi float [ %x, %aux.check ], [ %lacc.next, %aux.loop ]
  %pk = getelementptr inbounds i32, i32 addrspace(1)* %keys, i64 %idx
  %k = load i32, i32 addrspace(1)* %pk, align 4
  switch i32 %k, label %sw.join [
    i32 1, label %c1
    i32 2, label %c2
    i32 3, label %c3
    i32 4, label %c4
  ]

c1:
  %c1a = fmul float %xv, 2.000000e+00
  %c1b = fdiv float %c1a, 3.000000e+00
  %c1c = call float @llvm.sqrt.f32(float %c1b)
  %c1d = fadd float %c1c, 1.000000e+00
  %c1e = fmul float %c1d, %xv
  br label %sw.join

c2:
  %c2a = fmul float %xv, 3.000000e+00
  %c2b = fdiv float %c2a, 3.000000e+00
  %c2c = call float @llvm.sqrt.f32(float %c2b)
  %c2d = fadd float %c2c, 2.000000e+00
  %c2e = fmul float %c2d, %xv
  br label %sw.join

c3:
  %c3a = fmul float %xv, 4.000000e+00
  %c3b = fdiv float %c3a, 3.000000e+00
  %c3c = call float @llvm.sqrt.f32(float %c3b)
  %c3d = fadd float %c3c, 3.000000e+00
  %c3e = fmul float %c3d, %xv
  br label %sw.join

c4:
  %c4a = fmul float %xv, 5.000000e+00
  %c4b = fdiv float %c4a, 3.000000e+00
  %c4c = call float @llvm.sqrt.f32(float %c4b)
  %c4d = fadd float %c4c, 4.000000e+00
  %c4e = fmul float %c4d, %xv
  br label %sw.join

sw.join:
  %res = phi float [ 0.000000e+00, %sw.head ], [ %c1e, %c1 ], [ %c2e, %c2 ], [ %c3e, %c3 ], [ %c4e, %c4 ]
  %pout = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %res, float addrspace(1)* %pout, align 4
  br label %exit

exit:
  ret void
}

; 3) Outer divergent branch containing two isomorphic 2-level SwitchInst regions.
;    Tests R2R unification + post-R2R MultiWayMelder folding without IR errors.
define amdgpu_kernel void @test_post_r2r_nested_switch(float addrspace(1)* nocapture readonly %in,
                                                       i32 addrspace(1)* nocapture readonly %k1arr,
                                                       i32 addrspace(1)* nocapture readonly %k2arr,
                                                       float addrspace(1)* nocapture %out,
                                                       i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %inb = icmp ult i32 %tid, %n
  br i1 %inb, label %body, label %exit

body:
  %idx = zext i32 %tid to i64
  %p = getelementptr inbounds float, float addrspace(1)* %in, i64 %idx
  %x = load float, float addrspace(1)* %p, align 4
  %pk1 = getelementptr inbounds i32, i32 addrspace(1)* %k1arr, i64 %idx
  %k1 = load i32, i32 addrspace(1)* %pk1, align 4
  %pk2 = getelementptr inbounds i32, i32 addrspace(1)* %k2arr, i64 %idx
  %k2 = load i32, i32 addrspace(1)* %pk2, align 4
  %side = fcmp ogt float %x, 0.000000e+00
  br i1 %side, label %L.outer, label %R.outer

L.outer:
  switch i32 %k1, label %L.join [
    i32 1, label %L.in1
    i32 2, label %L.in2
  ]

L.in1:
  switch i32 %k2, label %L.join [
    i32 1, label %L.1a
    i32 2, label %L.1b
    i32 3, label %L.1c
  ]

L.1a:
  %la1 = fmul float %x, 1.500000e+00
  %la2 = call float @llvm.sqrt.f32(float %la1)
  %la3 = fadd float %la2, %x
  br label %L.join

L.1b:
  %lb1 = fmul float %x, 2.500000e+00
  %lb2 = call float @llvm.sqrt.f32(float %lb1)
  %lb3 = fadd float %lb2, %x
  br label %L.join

L.1c:
  %lc1 = fmul float %x, 3.500000e+00
  %lc2 = call float @llvm.sqrt.f32(float %lc1)
  %lc3 = fadd float %lc2, %x
  br label %L.join

L.in2:
  %l2a = fadd float %x, 7.000000e+00
  %l2b = call float @llvm.sqrt.f32(float %l2a)
  br label %L.join

L.join:
  %lres = phi float [ 0.000000e+00, %L.outer ], [ 0.000000e+00, %L.in1 ], [ %la3, %L.1a ], [ %lb3, %L.1b ], [ %lc3, %L.1c ], [ %l2b, %L.in2 ]
  %poutL = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %lres, float addrspace(1)* %poutL, align 4
  br label %exit

R.outer:
  %y = fneg float %x
  switch i32 %k1, label %R.join [
    i32 1, label %R.in1
    i32 2, label %R.in2
  ]

R.in1:
  switch i32 %k2, label %R.join [
    i32 1, label %R.1a
    i32 2, label %R.1b
    i32 3, label %R.1c
  ]

R.1a:
  %ra1 = fmul float %y, 1.500000e+00
  %ra2 = call float @llvm.sqrt.f32(float %ra1)
  %ra3 = fadd float %ra2, %y
  br label %R.join

R.1b:
  %rb1 = fmul float %y, 2.500000e+00
  %rb2 = call float @llvm.sqrt.f32(float %rb1)
  %rb3 = fadd float %rb2, %y
  br label %R.join

R.1c:
  %rc1 = fmul float %y, 3.500000e+00
  %rc2 = call float @llvm.sqrt.f32(float %rc1)
  %rc3 = fadd float %rc2, %y
  br label %R.join

R.in2:
  %r2a = fadd float %y, 7.000000e+00
  %r2b = call float @llvm.sqrt.f32(float %r2a)
  br label %R.join

R.join:
  %rres = phi float [ 0.000000e+00, %R.outer ], [ 0.000000e+00, %R.in1 ], [ %ra3, %R.1a ], [ %rb3, %R.1b ], [ %rc3, %R.1c ], [ %r2b, %R.in2 ]
  %poutR = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %rres, float addrspace(1)* %poutR, align 4
  br label %exit

exit:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
