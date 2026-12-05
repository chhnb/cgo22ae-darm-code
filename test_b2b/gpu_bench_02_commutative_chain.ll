; CHECK-LABEL: define amdgpu_kernel void @bench_commutative_chain(
; CHECK: b2b.shared:
; CHECK-COUNT-1: = select i1
; CHECK: ret void
; GPU End-to-End Benchmark 2: Deep Commutative FP Chain inside Loop
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare i32 @llvm.amdgcn.workgroup.id.x() #0

define amdgpu_kernel void @bench_commutative_chain(float addrspace(1)* noalias %A,
                                                   float addrspace(1)* noalias %B,
                                                   float addrspace(1)* noalias %C,
                                                   float addrspace(1)* noalias %Out,
                                                   i32 %N) {
entry:
  %bid = call i32 @llvm.amdgcn.workgroup.id.x()
  %tid = call i32 @llvm.amdgcn.workitem.id.x()
  %base = shl i32 %bid, 8
  %gid = add i32 %base, %tid
  %inb = icmp slt i32 %gid, %N
  br i1 %inb, label %loop.pre, label %exit

loop.pre:
  %g64 = sext i32 %gid to i64
  %pA = getelementptr inbounds float, float addrspace(1)* %A, i64 %g64
  %pB = getelementptr inbounds float, float addrspace(1)* %B, i64 %g64
  %pC = getelementptr inbounds float, float addrspace(1)* %C, i64 %g64
  %x0 = load float, float addrspace(1)* %pA, align 4
  %y = load float, float addrspace(1)* %pB, align 4
  %z = load float, float addrspace(1)* %pC, align 4
  %bit = and i32 %tid, 1
  %cmp = icmp eq i32 %bit, 0
  br label %loop

loop:
  %k = phi i32 [ 0, %loop.pre ], [ %k.next, %if.end ]
  %x = phi float [ %x0, %loop.pre ], [ %x.next, %if.end ]
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %t1 = fadd float %x, %y
  %t2 = fmul float %t1, %z
  %t3 = fadd float %t2, %x
  %t4 = fmul float %t3, %y
  %t5 = fadd float %t4, %z
  %t6 = fmul float %t5, 5.000000e-01
  %t7 = fadd float %t6, 1.250000e-01
  br label %if.end

if.else:
  %u1 = fadd float %y, %x
  %u2 = fmul float %z, %u1
  %u3 = fadd float %x, %u2
  %u4 = fmul float %y, %u3
  %u5 = fadd float %z, %u4
  %u6 = fmul float 5.000000e-01, %u5
  %u7 = fadd float 2.500000e-01, %u6
  br label %if.end

if.end:
  %x.next = phi float [ %t7, %if.then ], [ %u7, %if.else ]
  %k.next = add nuw nsw i32 %k, 1
  %cond = icmp slt i32 %k.next, 128
  br i1 %cond, label %loop, label %store.out

store.out:
  %pO = getelementptr inbounds float, float addrspace(1)* %Out, i64 %g64
  store float %x.next, float addrspace(1)* %pO, align 4
  br label %exit

exit:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
