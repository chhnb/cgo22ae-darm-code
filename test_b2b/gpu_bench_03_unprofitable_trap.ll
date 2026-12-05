; CHECK-LABEL: define amdgpu_kernel void @bench_unprofitable_trap(
; CHECK: b2b.shared:
; CHECK: ret void
; GPU End-to-End Benchmark 3: Unprofitable Trap inside Loop
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0
declare i32 @llvm.amdgcn.workgroup.id.x() #0

define amdgpu_kernel void @bench_unprofitable_trap(float addrspace(1)* noalias %A,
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
  %acc = phi float [ %x0, %loop.pre ], [ %acc.next, %if.end ]
  br i1 %cmp, label %if.then, label %if.else

if.then:
  %t1 = fadd float %acc, %y
  %t2 = fsub float %t1, %z
  %t3 = fmul float %t2, 7.500000e-01
  %pO1 = getelementptr inbounds float, float addrspace(1)* %Out, i64 %g64
  store float %t3, float addrspace(1)* %pO1, align 4
  br label %if.end

if.else:
  ; Completely different type/memory side-effect (stores to C as i32 bitcast)
  %u1 = fadd float %y, %z
  %u2 = fmul float %u1, %acc
  %u3 = fsub float %u2, 6.250000e-02
  %ui = bitcast float %u3 to i32
  %pCi = bitcast float addrspace(1)* %pC to i32 addrspace(1)*
  store i32 %ui, i32 addrspace(1)* %pCi, align 4
  br label %if.end

if.end:
  %acc.next = phi float [ %t3, %if.then ], [ %u3, %if.else ]
  %k.next = add nuw nsw i32 %k, 1
  %cond = icmp slt i32 %k.next, 64
  br i1 %cond, label %loop, label %store.out

store.out:
  %pO = getelementptr inbounds float, float addrspace(1)* %Out, i64 %g64
  store float %acc.next, float addrspace(1)* %pO, align 4
  br label %exit

exit:
  ret void
}

attributes #0 = { nounwind readnone speculatable willreturn }
