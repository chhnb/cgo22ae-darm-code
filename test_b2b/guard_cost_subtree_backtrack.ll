; The inner backtrack arms can merge, and the outer subtree candidate would
; need to guard an LDS store. Keep the original outer split and the store on
; its original edge, with neither an inner split nor a new store guard.
; CHECK-LABEL: define amdgpu_kernel void @nqu_retained_execz_guard(
; CHECK: while.body:
; CHECK-NOT: predication.split
; CHECK: br i1 %exhausted, label %join, label %if.else
; CHECK: if.else:
; CHECK-NEXT: %p = getelementptr i32, i32 addrspace(3)* %state
; CHECK-NEXT: %updated = or i32 %used, 32
; CHECK-NEXT: store i32 %updated, i32 addrspace(3)* %p, align 4
; CHECK-NEXT: %no.choice = icmp eq i32 %used, 0
; CHECK-NEXT: %next = add nsw i32 %depth, 1
; CHECK-NEXT: %at.limit = icmp eq i32 %next, %limit
; CHECK-NEXT: %[[INNER:[0-9]+]] = select i1 %no.choice, i1 true, i1 %at.limit
; CHECK-NEXT: br label %join
; CHECK-EMPTY:
; CHECK-NEXT: join:
; CHECK-NEXT: %[[BACK:[0-9]+]] = phi i1 [ true, %while.body ], [ %[[INNER]], %if.else ]
; CHECK: %[[DEC:[0-9]+]] = add nsw i32 %depth, -1
; CHECK-NEXT: %result = select i1 %[[BACK]], i32 %[[DEC]], i32
; CHECK-NOT: br
; CHECK-NOT: predication.split
; CHECK: store i32 %result, i32 addrspace(1)* %slot
; CHECK-NEXT: ret void

target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

declare i32 @llvm.amdgcn.workitem.id.x() #0

define amdgpu_kernel void @nqu_retained_execz_guard(i32 addrspace(1)* %out,
                                      i32 addrspace(3)* %state,
                                      i32 %depth, i32 %mask, i32 %limit) {
while.body:
  %lane = call i32 @llvm.amdgcn.workitem.id.x()
  %used = and i32 %lane, %mask
  %exhausted = icmp eq i32 %used, %mask
  br i1 %exhausted, label %if.then46, label %if.else

if.then46:
  %back = add nsw i32 %depth, -1
  br label %join

if.else:
  %p = getelementptr i32, i32 addrspace(3)* %state, i32 %lane
  %updated = or i32 %used, 32
  store i32 %updated, i32 addrspace(3)* %p, align 4
  %no.choice = icmp eq i32 %used, 0
  br i1 %no.choice, label %if.else124, label %if.then64

if.else124:
  %back2 = add nsw i32 %depth, -1
  br label %join

if.then64:
  %next = add nsw i32 %depth, 1
  %at.limit = icmp eq i32 %next, %limit
  br i1 %at.limit, label %if.then67, label %if.else69

if.then67:
  %back3 = add nsw i32 %depth, -1
  br label %join

if.else69:
  br label %join

join:
  %result = phi i32 [ %back, %if.then46 ], [ %back2, %if.else124 ],
                    [ %back3, %if.then67 ], [ %next, %if.else69 ]
  %slot = getelementptr i32, i32 addrspace(1)* %out, i32 %lane
  store i32 %result, i32 addrspace(1)* %slot, align 4
  ret void
}

attributes #0 = { nounwind readnone speculatable }
