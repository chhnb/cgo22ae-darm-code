; CHECK-LABEL: define amdgpu_kernel void @test_switch_r2r(
; CHECK: = select i1
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @test_chain_loaded_condition_and_loop_tail(
; CHECK: br i1 %c0, label %[[GATE:[a-zA-Z0-9._]+]], label %b1
; CHECK: b1:
; CHECK: br label %[[GATE]]
; CHECK: [[GATE]]:
; CHECK: %[[TAKE:[0-9]+]] = phi i1 [ true, %b0 ], [ %c1, %b1 ]
; CHECK: = phi i1 [ true, %b0 ], [ false, %b1 ]
; CHECK: br i1 %[[TAKE]], label %merged.bb, label %tail.loop
; CHECK: ret void
; CHECK-LABEL: define amdgpu_kernel void @test_b2r_cyclic_reject(
; Cyclic B2R must be rejected (0 selects).
; CHECK-NOT: = select i1
; CHECK: ret void
; Cover R2R switch melding, a short-circuit chain with a loaded condition
; and a loop tail, and rejection of cyclic B2R replication.

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare float @llvm.sqrt.f32(float) #0

; 1) Two structurally identical SwitchInst regions across a divergent branch.
;    RegionComparator + RegionMelder should meld them into a single unified
;    switch region with a selected switch key.
define amdgpu_kernel void @test_switch_r2r(float addrspace(1)* nocapture readonly %in,
                                           i32 addrspace(1)* nocapture readonly %keys,
                                           float addrspace(1)* nocapture %out,
                                           i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %inb = icmp ult i32 %tid, %n
  br i1 %inb, label %body, label %exit

body:
  %idx = zext i32 %tid to i64
  %p_in = getelementptr inbounds float, float addrspace(1)* %in, i64 %idx
  %x = load float, float addrspace(1)* %p_in, align 4
  %p_k = getelementptr inbounds i32, i32 addrspace(1)* %keys, i64 %idx
  %k = load i32, i32 addrspace(1)* %p_k, align 4
  %cmp = fcmp ogt float %x, 0.000000e+00
  br i1 %cmp, label %left.sw, label %right.sw

left.sw:
  %kl = add i32 %k, 1
  switch i32 %kl, label %left.join [
    i32 1, label %l.c1
    i32 2, label %l.c2
    i32 3, label %l.c3
  ]

l.c1:
  %l1a = fmul float %x, 2.000000e+00
  %l1b = call float @llvm.sqrt.f32(float %l1a)
  %l1c = fadd float %l1b, 1.000000e+00
  %l1d = fmul float %l1c, %x
  br label %left.join

l.c2:
  %l2a = fmul float %x, 3.000000e+00
  %l2b = call float @llvm.sqrt.f32(float %l2a)
  %l2c = fsub float %l2b, 1.000000e+00
  %l2d = fmul float %l2c, %x
  br label %left.join

l.c3:
  %l3a = fmul float %x, 4.000000e+00
  %l3b = call float @llvm.sqrt.f32(float %l3a)
  %l3c = fadd float %l3b, 2.000000e+00
  %l3d = fmul float %l3c, %x
  br label %left.join

left.join:
  %lres = phi float [ 0.000000e+00, %left.sw ], [ %l1d, %l.c1 ], [ %l2d, %l.c2 ], [ %l3d, %l.c3 ]
  %lfin = fadd float %lres, 1.000000e+00
  %p_ol = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %lfin, float addrspace(1)* %p_ol, align 4
  br label %exit

right.sw:
  %y = fneg float %x
  %kr = add i32 %k, 2
  switch i32 %kr, label %right.join [
    i32 1, label %r.c1
    i32 2, label %r.c2
    i32 3, label %r.c3
  ]

r.c1:
  %r1a = fmul float %y, 2.000000e+00
  %r1b = call float @llvm.sqrt.f32(float %r1a)
  %r1c = fadd float %r1b, 1.000000e+00
  %r1d = fmul float %r1c, %y
  br label %right.join

r.c2:
  %r2a = fmul float %y, 3.000000e+00
  %r2b = call float @llvm.sqrt.f32(float %r2a)
  %r2c = fsub float %r2b, 1.000000e+00
  %r2d = fmul float %r2c, %y
  br label %right.join

r.c3:
  %r3a = fmul float %y, 4.000000e+00
  %r3b = call float @llvm.sqrt.f32(float %r3a)
  %r3c = fadd float %r3b, 2.000000e+00
  %r3d = fmul float %r3c, %y
  br label %right.join

right.join:
  %rres = phi float [ 0.000000e+00, %right.sw ], [ %r1d, %r.c1 ], [ %r2d, %r.c2 ], [ %r3d, %r.c3 ]
  %rfin = fsub float %rres, 1.000000e+00
  %p_or = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %rfin, float addrspace(1)* %p_or, align 4
  br label %exit

exit:
  ret void
}

; The second condition uses a load shared by its arm and the remaining loop.
; Preserve short-circuit execution of the load when combining the conditions.
define amdgpu_kernel void @test_chain_loaded_condition_and_loop_tail(float addrspace(1)* nocapture readonly %a,
                                                   float addrspace(1)* nocapture readonly %b,
                                                   float addrspace(1)* nocapture %out,
                                                   i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %inb = icmp ult i32 %tid, %n
  br i1 %inb, label %b0, label %exit

b0:
  %idx = zext i32 %tid to i64
  %pa = getelementptr inbounds float, float addrspace(1)* %a, i64 %idx
  %va = load float, float addrspace(1)* %pa, align 4
  %c0 = fcmp olt float %va, 0.000000e+00
  br i1 %c0, label %arm0, label %b1

arm0:
  %a0 = fmul float %va, %va
  %a1 = fadd float %a0, 1.000000e+00
  %a2 = call float @llvm.sqrt.f32(float %a1)
  %a3 = fdiv float %a2, 3.000000e+00
  %a4 = fmul float %a3, %a2
  %a5 = fadd float %a4, 2.000000e+00
  %a6 = call float @llvm.sqrt.f32(float %a5)
  %a7 = fmul float %a6, %a3
  %po0 = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %a7, float addrspace(1)* %po0, align 4
  br label %exit

b1:
  %pb = getelementptr inbounds float, float addrspace(1)* %b, i64 %idx
  %vb = load float, float addrspace(1)* %pb, align 4
  %c1 = fcmp olt float %vb, 1.000000e+00
  br i1 %c1, label %arm1, label %tail.loop

arm1:
  %b0v = fmul float %vb, %vb
  %b1v = fadd float %b0v, 1.000000e+00
  %b2v = call float @llvm.sqrt.f32(float %b1v)
  %b3v = fdiv float %b2v, 3.000000e+00
  %b4v = fmul float %b3v, %b2v
  %b5v = fadd float %b4v, 2.000000e+00
  %b6v = call float @llvm.sqrt.f32(float %b5v)
  %b7v = fmul float %b6v, %b3v
  %po1 = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %b7v, float addrspace(1)* %po1, align 4
  br label %exit

tail.loop:
  %iv = phi i32 [ 0, %b1 ], [ %iv.next, %tail.loop ]
  %acc = phi float [ %vb, %b1 ], [ %acc.next, %tail.loop ]
  %acc.next = fadd float %acc, %va
  %iv.next = add nuw nsw i32 %iv, 1
  %lcmp = icmp eq i32 %iv.next, 8
  br i1 %lcmp, label %tail.done, label %tail.loop

tail.done:
  %po2 = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %acc.next, float addrspace(1)* %po2, align 4
  br label %exit

exit:
  ret void
}

; 3) B2R cyclic region guard: matching a single block outside a loop with a
;    block inside a loop must be rejected cleanly (no OOM or infinite loop).
define amdgpu_kernel void @test_b2r_cyclic_reject(float addrspace(1)* nocapture readonly %in,
                                                  float addrspace(1)* nocapture %out,
                                                  i32 %n) {
entry:
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %inb = icmp ult i32 %tid, %n
  br i1 %inb, label %div, label %exit

div:
  %idx = zext i32 %tid to i64
  %pi = getelementptr inbounds float, float addrspace(1)* %in, i64 %idx
  %x = load float, float addrspace(1)* %pi, align 4
  %c = fcmp olt float %x, 0.000000e+00
  br i1 %c, label %fast, label %loop.pre

fast:
  %f1 = fmul float %x, 2.000000e+00
  %f2 = fadd float %f1, 1.000000e+00
  br label %join

loop.pre:
  br label %loop.hdr

loop.hdr:
  %iv = phi i32 [ 0, %loop.pre ], [ %iv.n, %loop.latch ]
  %v = phi float [ %x, %loop.pre ], [ %l2, %loop.latch ]
  %iv.n = add nuw nsw i32 %iv, 1
  %done = icmp eq i32 %iv.n, 4
  br i1 %done, label %join, label %loop.latch

loop.latch:
  %l1 = fmul float %v, 2.000000e+00
  %l2 = fadd float %l1, 1.000000e+00
  br label %loop.hdr

join:
  %res = phi float [ %f2, %fast ], [ %v, %loop.hdr ]
  %po = getelementptr inbounds float, float addrspace(1)* %out, i64 %idx
  store float %res, float addrspace(1)* %po, align 4
  br label %exit

exit:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
