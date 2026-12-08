; ModuleID = '/home/chh/cgo22ae-darm-v7/benchmarks_oss/kernels/rsbench_faddeeva.hip'
source_filename = "/home/chh/cgo22ae-darm-v7/benchmarks_oss/kernels/rsbench_faddeeva.hip"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

@__const.rsbench_faddeeva_kernel.an = private unnamed_addr addrspace(4) constant [10 x double] [double 0x3FD1A75DA77B03AC, double 2.245740e-01, double 0x3FC467B51AFF5FC7, double 0x3FB94228EF6278F1, double 0x3FAB42D0E001DDD1, double 0x3F99A74553C72771, double 0x3F850C5AAC48F3BA, double 0x3F6E1D7984F391AA, double 0x3F52C8BE8F0B3A0A, double 3.117570e-04], align 16
@__const.rsbench_faddeeva_kernel.neg_1n = private unnamed_addr addrspace(4) constant [10 x double] [double -1.000000e+00, double 1.000000e+00, double -1.000000e+00, double 1.000000e+00, double -1.000000e+00, double 1.000000e+00, double -1.000000e+00, double 1.000000e+00, double -1.000000e+00, double 1.000000e+00], align 16
@__const.rsbench_faddeeva_kernel.den = private unnamed_addr addrspace(4) constant [10 x double] [double 0x4023BD3CBC48F10B, double 0x4043BD3CDDD6E04C, double 0x405634E4649906CD, double 0x4063BD3D07C84B5E, double 0x406ED7AEE631F8A1, double 0x407634E48E8A71DE, double 0x407E39C504816F00, double 0x4083BD3CD35A8588, double 0x4088FB810624DD2F, double 0x408ED7AEE631F8A1], align 16

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @rsbench_faddeeva_kernel(double addrspace(1)* noalias nocapture readonly %inR.coerce, double addrspace(1)* noalias nocapture readonly %inI.coerce, double addrspace(1)* noalias nocapture %outR.coerce, double addrspace(1)* noalias nocapture %outI.coerce, i32 %n) local_unnamed_addr #0 {
entry:
  %an = alloca [10 x double], align 16, addrspace(5)
  %neg_1n = alloca [10 x double], align 16, addrspace(5)
  %den = alloca [10 x double], align 16, addrspace(5)
  %0 = tail call i32 @llvm.amdgcn.workgroup.id.x() #4
  %1 = tail call i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr() #4
  %arrayidx.i.i = getelementptr inbounds i8, i8 addrspace(4)* %1, i64 12
  %2 = bitcast i8 addrspace(4)* %arrayidx.i.i to i16 addrspace(4)*
  %3 = load i16, i16 addrspace(4)* %2, align 4, !tbaa !3
  %conv.i.i = zext i16 %3 to i32
  %mul = mul i32 %0, %conv.i.i
  %4 = tail call i32 @llvm.amdgcn.workitem.id.x() #4, !range !7
  %add = add i32 %mul, %4
  %cmp.not = icmp slt i32 %add, %n
  br i1 %cmp.not, label %if.end, label %cleanup

if.end:                                           ; preds = %entry
  %idxprom = sext i32 %add to i64
  %arrayidx315 = getelementptr inbounds double, double addrspace(1)* %inR.coerce, i64 %idxprom
  %5 = load double, double addrspace(1)* %arrayidx315, align 8, !tbaa !8
  %arrayidx8316 = getelementptr inbounds double, double addrspace(1)* %inI.coerce, i64 %idxprom
  %6 = load double, double addrspace(1)* %arrayidx8316, align 8, !tbaa !8
  %mul.i487 = fmul contract double %5, %5
  %mul4.i488 = fmul contract double %6, %6
  %add.i489 = fadd contract double %mul.i487, %mul4.i488
  %call.i.i490 = tail call contract double @__ocml_sqrt_f64(double %add.i489) #5
  %cmp10 = fcmp contract olt double %call.i.i490, 6.000000e+00
  br i1 %cmp10, label %if.then11, label %if.else

if.then11:                                        ; preds = %if.end
  %7 = bitcast [10 x double] addrspace(5)* %an to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 80, i8 addrspace(5)* %7) #4
  call void @llvm.memcpy.p5i8.p4i8.i64(i8 addrspace(5)* align 16 dereferenceable(80) %7, i8 addrspace(4)* align 16 dereferenceable(80) bitcast ([10 x double] addrspace(4)* @__const.rsbench_faddeeva_kernel.an to i8 addrspace(4)*), i64 80, i1 false)
  %8 = bitcast [10 x double] addrspace(5)* %neg_1n to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 80, i8 addrspace(5)* %8) #4
  call void @llvm.memcpy.p5i8.p4i8.i64(i8 addrspace(5)* align 16 dereferenceable(80) %8, i8 addrspace(4)* align 16 dereferenceable(80) bitcast ([10 x double] addrspace(4)* @__const.rsbench_faddeeva_kernel.neg_1n to i8 addrspace(4)*), i64 80, i1 false)
  %9 = bitcast [10 x double] addrspace(5)* %den to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 80, i8 addrspace(5)* %9) #4
  call void @llvm.memcpy.p5i8.p4i8.i64(i8 addrspace(5)* align 16 dereferenceable(80) %9, i8 addrspace(4)* align 16 dereferenceable(80) bitcast ([10 x double] addrspace(4)* @__const.rsbench_faddeeva_kernel.den to i8 addrspace(4)*), i64 80, i1 false)
  %mul.i479 = fmul contract double %5, 0.000000e+00
  %mul6.i480 = fmul contract double %6, 1.200000e+01
  %sub.i481 = fsub contract double %mul.i479, %mul6.i480
  %mul10.i482 = fmul contract double %6, 0.000000e+00
  %mul13.i483 = fmul contract double %5, 1.200000e+01
  %add.i484 = fadd contract double %mul13.i483, %mul10.i482
  %div.i469 = fmul contract double %sub.i481, 0x3F50000000000000
  %add.i470 = fadd contract double %div.i469, 1.000000e+00
  %mul.i471 = fmul contract double %add.i470, %add.i470
  %mul2.i = fmul contract double %mul.i471, %mul.i471
  %mul3.i = fmul contract double %mul2.i, %mul2.i
  %mul4.i = fmul contract double %mul3.i, %mul3.i
  %mul5.i472 = fmul contract double %mul4.i, %mul4.i
  %mul6.i473 = fmul contract double %mul5.i472, %mul5.i472
  %mul7.i = fmul contract double %mul6.i473, %mul6.i473
  %mul8.i = fmul contract double %mul7.i, %mul7.i
  %mul9.i474 = fmul contract double %mul8.i, %mul8.i
  %mul10.i475 = fmul contract double %mul9.i474, %mul9.i474
  %call.i.i = tail call contract double @__ocml_cos_f64(double %add.i484) #5
  %mul12.i476 = fmul contract double %mul10.i475, %call.i.i
  %call.i3.i = tail call contract double @__ocml_sin_f64(double %add.i484) #5
  %mul15.i = fmul contract double %mul10.i475, %call.i3.i
  %sub.i465 = fsub contract double 1.000000e+00, %mul12.i476
  %sub7.i466 = fsub contract double 0.000000e+00, %mul15.i
  %mul.i459 = fmul contract double %sub.i465, 0.000000e+00
  %sub.i460 = fsub contract double %mul.i459, %sub7.i466
  %mul10.i461 = fmul contract double %sub7.i466, 0.000000e+00
  %add.i462 = fadd contract double %sub.i465, %mul10.i461
  %sub.i453 = fsub contract double %mul13.i483, %mul10.i482
  %add.i456 = fadd contract double %mul.i479, %mul6.i480
  %mul5.i439 = fmul contract double %add.i456, %add.i456
  %mul9.i441 = fmul contract double %sub.i453, %sub.i460
  %mul12.i442 = fmul contract double %add.i456, %add.i462
  %add13.i443 = fadd contract double %mul9.i441, %mul12.i442
  %mul17.i445 = fmul contract double %sub.i453, %add.i462
  %mul20.i446 = fmul contract double %add.i456, %sub.i460
  %sub.i447 = fsub contract double %mul17.i445, %mul20.i446
  %sub.i432 = fsub contract double %mul.i487, %mul4.i488
  %mul10.i433 = fmul contract double %5, %6
  %add.i435 = fadd contract double %mul10.i433, %mul10.i433
  %mul.i422 = fmul contract double %sub.i432, 1.440000e+02
  %mul6.i423 = fmul contract double %add.i435, 0.000000e+00
  %sub.i424 = fsub contract double %mul.i422, %mul6.i423
  %mul10.i425 = fmul contract double %add.i435, 1.440000e+02
  %mul13.i426 = fmul contract double %sub.i432, 0.000000e+00
  %add.i427 = fadd contract double %mul10.i425, %mul13.i426
  %mul6.i395 = fmul contract double %mul15.i, 0.000000e+00
  %mul13.i398 = fmul contract double %mul12.i476, 0.000000e+00
  %sub7.i = fsub contract double 0.000000e+00, %add.i427
  %mul5.i376 = fmul contract double %sub7.i, %sub7.i
  %mul.i394 = fneg contract double %mul12.i476
  %sub.i396 = fsub contract double %mul.i394, %mul6.i395
  %add.i399 = fsub contract double %mul13.i398, %mul15.i
  %sub.i391 = fadd contract double %sub.i396, -1.000000e+00
  %sub.i388 = fsub contract double 0x4023BD3CBC48F10B, %sub.i424
  %mul.i375 = fmul contract double %sub.i388, %sub.i388
  %add.i377 = fadd contract double %mul5.i376, %mul.i375
  %mul9.i378 = fmul contract double %sub.i388, %sub.i391
  %mul12.i379 = fmul contract double %sub7.i, %add.i399
  %add13.i380 = fadd contract double %mul12.i379, %mul9.i378
  %div.i381 = fdiv contract double %add13.i380, %add.i377
  %mul17.i382 = fmul contract double %add.i399, %sub.i388
  %mul20.i383 = fmul contract double %sub7.i, %sub.i391
  %sub.i384 = fsub contract double %mul17.i382, %mul20.i383
  %div21.i385 = fdiv contract double %sub.i384, %add.i377
  %mul.i367 = fmul contract double %div.i381, 0x3FD1A75DA77B03AC
  %mul6.i368 = fmul contract double %div21.i385, 0.000000e+00
  %sub.i369 = fsub contract double %mul.i367, %mul6.i368
  %mul10.i370 = fmul contract double %div21.i385, 0x3FD1A75DA77B03AC
  %mul13.i371 = fmul contract double %div.i381, 0.000000e+00
  %add.i372 = fadd contract double %mul10.i370, %mul13.i371
  %add.i363 = fadd contract double %sub.i369, 0.000000e+00
  %add7.i364 = fadd contract double %add.i372, 0.000000e+00
  %sub.i396.1 = fsub contract double %mul12.i476, %mul6.i395
  %add.i399.1 = fadd contract double %mul13.i398, %mul15.i
  %sub.i391.1 = fadd contract double %sub.i396.1, -1.000000e+00
  %sub.i388.1 = fsub contract double 0x4043BD3CDDD6E04C, %sub.i424
  %mul.i375.1 = fmul contract double %sub.i388.1, %sub.i388.1
  %add.i377.1 = fadd contract double %mul5.i376, %mul.i375.1
  %mul9.i378.1 = fmul contract double %sub.i388.1, %sub.i391.1
  %mul12.i379.1 = fmul contract double %sub7.i, %add.i399.1
  %add13.i380.1 = fadd contract double %mul12.i379.1, %mul9.i378.1
  %div.i381.1 = fdiv contract double %add13.i380.1, %add.i377.1
  %mul17.i382.1 = fmul contract double %add.i399.1, %sub.i388.1
  %mul20.i383.1 = fmul contract double %sub7.i, %sub.i391.1
  %sub.i384.1 = fsub contract double %mul17.i382.1, %mul20.i383.1
  %div21.i385.1 = fdiv contract double %sub.i384.1, %add.i377.1
  %mul.i367.1 = fmul contract double %div.i381.1, 2.245740e-01
  %mul6.i368.1 = fmul contract double %div21.i385.1, 0.000000e+00
  %sub.i369.1 = fsub contract double %mul.i367.1, %mul6.i368.1
  %mul10.i370.1 = fmul contract double %div21.i385.1, 2.245740e-01
  %mul13.i371.1 = fmul contract double %div.i381.1, 0.000000e+00
  %add.i372.1 = fadd contract double %mul10.i370.1, %mul13.i371.1
  %add.i363.1 = fadd contract double %add.i363, %sub.i369.1
  %add7.i364.1 = fadd contract double %add7.i364, %add.i372.1
  %arrayidx38319.2 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 2
  %10 = load double, double addrspace(5)* %arrayidx38319.2, align 16, !tbaa !8
  %mul.i394.2 = fmul contract double %mul12.i476, %10
  %sub.i396.2 = fsub contract double %mul.i394.2, %mul6.i395
  %mul10.i397.2 = fmul contract double %mul15.i, %10
  %add.i399.2 = fadd contract double %mul13.i398, %mul10.i397.2
  %sub.i391.2 = fadd contract double %sub.i396.2, -1.000000e+00
  %arrayidx48320.2 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 2
  %11 = load double, double addrspace(5)* %arrayidx48320.2, align 16, !tbaa !8
  %sub.i388.2 = fsub contract double %11, %sub.i424
  %arrayidx55321.2 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 2
  %12 = load double, double addrspace(5)* %arrayidx55321.2, align 16, !tbaa !8
  %mul.i375.2 = fmul contract double %sub.i388.2, %sub.i388.2
  %add.i377.2 = fadd contract double %mul5.i376, %mul.i375.2
  %mul9.i378.2 = fmul contract double %sub.i388.2, %sub.i391.2
  %mul12.i379.2 = fmul contract double %sub7.i, %add.i399.2
  %add13.i380.2 = fadd contract double %mul12.i379.2, %mul9.i378.2
  %div.i381.2 = fdiv contract double %add13.i380.2, %add.i377.2
  %mul17.i382.2 = fmul contract double %add.i399.2, %sub.i388.2
  %mul20.i383.2 = fmul contract double %sub7.i, %sub.i391.2
  %sub.i384.2 = fsub contract double %mul17.i382.2, %mul20.i383.2
  %div21.i385.2 = fdiv contract double %sub.i384.2, %add.i377.2
  %mul.i367.2 = fmul contract double %12, %div.i381.2
  %mul6.i368.2 = fmul contract double %div21.i385.2, 0.000000e+00
  %sub.i369.2 = fsub contract double %mul.i367.2, %mul6.i368.2
  %mul10.i370.2 = fmul contract double %12, %div21.i385.2
  %mul13.i371.2 = fmul contract double %div.i381.2, 0.000000e+00
  %add.i372.2 = fadd contract double %mul10.i370.2, %mul13.i371.2
  %add.i363.2 = fadd contract double %add.i363.1, %sub.i369.2
  %add7.i364.2 = fadd contract double %add7.i364.1, %add.i372.2
  %arrayidx38319.3 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 3
  %13 = load double, double addrspace(5)* %arrayidx38319.3, align 8, !tbaa !8
  %mul.i394.3 = fmul contract double %mul12.i476, %13
  %sub.i396.3 = fsub contract double %mul.i394.3, %mul6.i395
  %mul10.i397.3 = fmul contract double %mul15.i, %13
  %add.i399.3 = fadd contract double %mul13.i398, %mul10.i397.3
  %sub.i391.3 = fadd contract double %sub.i396.3, -1.000000e+00
  %arrayidx48320.3 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 3
  %14 = load double, double addrspace(5)* %arrayidx48320.3, align 8, !tbaa !8
  %sub.i388.3 = fsub contract double %14, %sub.i424
  %arrayidx55321.3 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 3
  %15 = load double, double addrspace(5)* %arrayidx55321.3, align 8, !tbaa !8
  %mul.i375.3 = fmul contract double %sub.i388.3, %sub.i388.3
  %add.i377.3 = fadd contract double %mul5.i376, %mul.i375.3
  %mul9.i378.3 = fmul contract double %sub.i388.3, %sub.i391.3
  %mul12.i379.3 = fmul contract double %sub7.i, %add.i399.3
  %add13.i380.3 = fadd contract double %mul12.i379.3, %mul9.i378.3
  %div.i381.3 = fdiv contract double %add13.i380.3, %add.i377.3
  %mul17.i382.3 = fmul contract double %add.i399.3, %sub.i388.3
  %mul20.i383.3 = fmul contract double %sub7.i, %sub.i391.3
  %sub.i384.3 = fsub contract double %mul17.i382.3, %mul20.i383.3
  %div21.i385.3 = fdiv contract double %sub.i384.3, %add.i377.3
  %mul.i367.3 = fmul contract double %15, %div.i381.3
  %mul6.i368.3 = fmul contract double %div21.i385.3, 0.000000e+00
  %sub.i369.3 = fsub contract double %mul.i367.3, %mul6.i368.3
  %mul10.i370.3 = fmul contract double %15, %div21.i385.3
  %mul13.i371.3 = fmul contract double %div.i381.3, 0.000000e+00
  %add.i372.3 = fadd contract double %mul10.i370.3, %mul13.i371.3
  %add.i363.3 = fadd contract double %add.i363.2, %sub.i369.3
  %add7.i364.3 = fadd contract double %add7.i364.2, %add.i372.3
  %arrayidx38319.4 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 4
  %16 = load double, double addrspace(5)* %arrayidx38319.4, align 16, !tbaa !8
  %mul.i394.4 = fmul contract double %mul12.i476, %16
  %sub.i396.4 = fsub contract double %mul.i394.4, %mul6.i395
  %mul10.i397.4 = fmul contract double %mul15.i, %16
  %add.i399.4 = fadd contract double %mul13.i398, %mul10.i397.4
  %sub.i391.4 = fadd contract double %sub.i396.4, -1.000000e+00
  %arrayidx48320.4 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 4
  %17 = load double, double addrspace(5)* %arrayidx48320.4, align 16, !tbaa !8
  %sub.i388.4 = fsub contract double %17, %sub.i424
  %arrayidx55321.4 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 4
  %18 = load double, double addrspace(5)* %arrayidx55321.4, align 16, !tbaa !8
  %mul.i375.4 = fmul contract double %sub.i388.4, %sub.i388.4
  %add.i377.4 = fadd contract double %mul5.i376, %mul.i375.4
  %mul9.i378.4 = fmul contract double %sub.i388.4, %sub.i391.4
  %mul12.i379.4 = fmul contract double %sub7.i, %add.i399.4
  %add13.i380.4 = fadd contract double %mul12.i379.4, %mul9.i378.4
  %div.i381.4 = fdiv contract double %add13.i380.4, %add.i377.4
  %mul17.i382.4 = fmul contract double %add.i399.4, %sub.i388.4
  %mul20.i383.4 = fmul contract double %sub7.i, %sub.i391.4
  %sub.i384.4 = fsub contract double %mul17.i382.4, %mul20.i383.4
  %div21.i385.4 = fdiv contract double %sub.i384.4, %add.i377.4
  %mul.i367.4 = fmul contract double %18, %div.i381.4
  %mul6.i368.4 = fmul contract double %div21.i385.4, 0.000000e+00
  %sub.i369.4 = fsub contract double %mul.i367.4, %mul6.i368.4
  %mul10.i370.4 = fmul contract double %18, %div21.i385.4
  %mul13.i371.4 = fmul contract double %div.i381.4, 0.000000e+00
  %add.i372.4 = fadd contract double %mul10.i370.4, %mul13.i371.4
  %add.i363.4 = fadd contract double %add.i363.3, %sub.i369.4
  %add7.i364.4 = fadd contract double %add7.i364.3, %add.i372.4
  %arrayidx38319.5 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 5
  %19 = load double, double addrspace(5)* %arrayidx38319.5, align 8, !tbaa !8
  %mul.i394.5 = fmul contract double %mul12.i476, %19
  %sub.i396.5 = fsub contract double %mul.i394.5, %mul6.i395
  %mul10.i397.5 = fmul contract double %mul15.i, %19
  %add.i399.5 = fadd contract double %mul13.i398, %mul10.i397.5
  %sub.i391.5 = fadd contract double %sub.i396.5, -1.000000e+00
  %arrayidx48320.5 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 5
  %20 = load double, double addrspace(5)* %arrayidx48320.5, align 8, !tbaa !8
  %sub.i388.5 = fsub contract double %20, %sub.i424
  %arrayidx55321.5 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 5
  %21 = load double, double addrspace(5)* %arrayidx55321.5, align 8, !tbaa !8
  %mul.i375.5 = fmul contract double %sub.i388.5, %sub.i388.5
  %add.i377.5 = fadd contract double %mul5.i376, %mul.i375.5
  %mul9.i378.5 = fmul contract double %sub.i388.5, %sub.i391.5
  %mul12.i379.5 = fmul contract double %sub7.i, %add.i399.5
  %add13.i380.5 = fadd contract double %mul12.i379.5, %mul9.i378.5
  %div.i381.5 = fdiv contract double %add13.i380.5, %add.i377.5
  %mul17.i382.5 = fmul contract double %add.i399.5, %sub.i388.5
  %mul20.i383.5 = fmul contract double %sub7.i, %sub.i391.5
  %sub.i384.5 = fsub contract double %mul17.i382.5, %mul20.i383.5
  %div21.i385.5 = fdiv contract double %sub.i384.5, %add.i377.5
  %mul.i367.5 = fmul contract double %21, %div.i381.5
  %mul6.i368.5 = fmul contract double %div21.i385.5, 0.000000e+00
  %sub.i369.5 = fsub contract double %mul.i367.5, %mul6.i368.5
  %mul10.i370.5 = fmul contract double %21, %div21.i385.5
  %mul13.i371.5 = fmul contract double %div.i381.5, 0.000000e+00
  %add.i372.5 = fadd contract double %mul10.i370.5, %mul13.i371.5
  %add.i363.5 = fadd contract double %add.i363.4, %sub.i369.5
  %add7.i364.5 = fadd contract double %add7.i364.4, %add.i372.5
  %arrayidx38319.6 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 6
  %22 = load double, double addrspace(5)* %arrayidx38319.6, align 16, !tbaa !8
  %mul.i394.6 = fmul contract double %mul12.i476, %22
  %sub.i396.6 = fsub contract double %mul.i394.6, %mul6.i395
  %mul10.i397.6 = fmul contract double %mul15.i, %22
  %add.i399.6 = fadd contract double %mul13.i398, %mul10.i397.6
  %sub.i391.6 = fadd contract double %sub.i396.6, -1.000000e+00
  %arrayidx48320.6 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 6
  %23 = load double, double addrspace(5)* %arrayidx48320.6, align 16, !tbaa !8
  %sub.i388.6 = fsub contract double %23, %sub.i424
  %arrayidx55321.6 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 6
  %24 = load double, double addrspace(5)* %arrayidx55321.6, align 16, !tbaa !8
  %mul.i375.6 = fmul contract double %sub.i388.6, %sub.i388.6
  %add.i377.6 = fadd contract double %mul5.i376, %mul.i375.6
  %mul9.i378.6 = fmul contract double %sub.i388.6, %sub.i391.6
  %mul12.i379.6 = fmul contract double %sub7.i, %add.i399.6
  %add13.i380.6 = fadd contract double %mul12.i379.6, %mul9.i378.6
  %div.i381.6 = fdiv contract double %add13.i380.6, %add.i377.6
  %mul17.i382.6 = fmul contract double %add.i399.6, %sub.i388.6
  %mul20.i383.6 = fmul contract double %sub7.i, %sub.i391.6
  %sub.i384.6 = fsub contract double %mul17.i382.6, %mul20.i383.6
  %div21.i385.6 = fdiv contract double %sub.i384.6, %add.i377.6
  %mul.i367.6 = fmul contract double %24, %div.i381.6
  %mul6.i368.6 = fmul contract double %div21.i385.6, 0.000000e+00
  %sub.i369.6 = fsub contract double %mul.i367.6, %mul6.i368.6
  %mul10.i370.6 = fmul contract double %24, %div21.i385.6
  %mul13.i371.6 = fmul contract double %div.i381.6, 0.000000e+00
  %add.i372.6 = fadd contract double %mul10.i370.6, %mul13.i371.6
  %add.i363.6 = fadd contract double %add.i363.5, %sub.i369.6
  %add7.i364.6 = fadd contract double %add7.i364.5, %add.i372.6
  %arrayidx38319.7 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 7
  %25 = load double, double addrspace(5)* %arrayidx38319.7, align 8, !tbaa !8
  %mul.i394.7 = fmul contract double %mul12.i476, %25
  %sub.i396.7 = fsub contract double %mul.i394.7, %mul6.i395
  %mul10.i397.7 = fmul contract double %mul15.i, %25
  %add.i399.7 = fadd contract double %mul13.i398, %mul10.i397.7
  %sub.i391.7 = fadd contract double %sub.i396.7, -1.000000e+00
  %arrayidx48320.7 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 7
  %26 = load double, double addrspace(5)* %arrayidx48320.7, align 8, !tbaa !8
  %sub.i388.7 = fsub contract double %26, %sub.i424
  %arrayidx55321.7 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 7
  %27 = load double, double addrspace(5)* %arrayidx55321.7, align 8, !tbaa !8
  %mul.i375.7 = fmul contract double %sub.i388.7, %sub.i388.7
  %add.i377.7 = fadd contract double %mul5.i376, %mul.i375.7
  %mul9.i378.7 = fmul contract double %sub.i388.7, %sub.i391.7
  %mul12.i379.7 = fmul contract double %sub7.i, %add.i399.7
  %add13.i380.7 = fadd contract double %mul12.i379.7, %mul9.i378.7
  %div.i381.7 = fdiv contract double %add13.i380.7, %add.i377.7
  %mul17.i382.7 = fmul contract double %add.i399.7, %sub.i388.7
  %mul20.i383.7 = fmul contract double %sub7.i, %sub.i391.7
  %sub.i384.7 = fsub contract double %mul17.i382.7, %mul20.i383.7
  %div21.i385.7 = fdiv contract double %sub.i384.7, %add.i377.7
  %mul.i367.7 = fmul contract double %27, %div.i381.7
  %mul6.i368.7 = fmul contract double %div21.i385.7, 0.000000e+00
  %sub.i369.7 = fsub contract double %mul.i367.7, %mul6.i368.7
  %mul10.i370.7 = fmul contract double %27, %div21.i385.7
  %mul13.i371.7 = fmul contract double %div.i381.7, 0.000000e+00
  %add.i372.7 = fadd contract double %mul10.i370.7, %mul13.i371.7
  %add.i363.7 = fadd contract double %add.i363.6, %sub.i369.7
  %add7.i364.7 = fadd contract double %add7.i364.6, %add.i372.7
  %arrayidx38319.8 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 8
  %28 = load double, double addrspace(5)* %arrayidx38319.8, align 16, !tbaa !8
  %mul.i394.8 = fmul contract double %mul12.i476, %28
  %sub.i396.8 = fsub contract double %mul.i394.8, %mul6.i395
  %mul10.i397.8 = fmul contract double %mul15.i, %28
  %add.i399.8 = fadd contract double %mul13.i398, %mul10.i397.8
  %sub.i391.8 = fadd contract double %sub.i396.8, -1.000000e+00
  %arrayidx48320.8 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 8
  %29 = load double, double addrspace(5)* %arrayidx48320.8, align 16, !tbaa !8
  %sub.i388.8 = fsub contract double %29, %sub.i424
  %arrayidx55321.8 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 8
  %30 = load double, double addrspace(5)* %arrayidx55321.8, align 16, !tbaa !8
  %mul.i375.8 = fmul contract double %sub.i388.8, %sub.i388.8
  %add.i377.8 = fadd contract double %mul5.i376, %mul.i375.8
  %mul9.i378.8 = fmul contract double %sub.i388.8, %sub.i391.8
  %mul12.i379.8 = fmul contract double %sub7.i, %add.i399.8
  %add13.i380.8 = fadd contract double %mul12.i379.8, %mul9.i378.8
  %div.i381.8 = fdiv contract double %add13.i380.8, %add.i377.8
  %mul17.i382.8 = fmul contract double %add.i399.8, %sub.i388.8
  %mul20.i383.8 = fmul contract double %sub7.i, %sub.i391.8
  %sub.i384.8 = fsub contract double %mul17.i382.8, %mul20.i383.8
  %div21.i385.8 = fdiv contract double %sub.i384.8, %add.i377.8
  %mul.i367.8 = fmul contract double %30, %div.i381.8
  %mul6.i368.8 = fmul contract double %div21.i385.8, 0.000000e+00
  %sub.i369.8 = fsub contract double %mul.i367.8, %mul6.i368.8
  %mul10.i370.8 = fmul contract double %30, %div21.i385.8
  %mul13.i371.8 = fmul contract double %div.i381.8, 0.000000e+00
  %add.i372.8 = fadd contract double %mul10.i370.8, %mul13.i371.8
  %add.i363.8 = fadd contract double %add.i363.7, %sub.i369.8
  %add7.i364.8 = fadd contract double %add7.i364.7, %add.i372.8
  %arrayidx38319.9 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %neg_1n, i32 0, i32 9
  %31 = load double, double addrspace(5)* %arrayidx38319.9, align 8, !tbaa !8
  %mul.i394.9 = fmul contract double %mul12.i476, %31
  %sub.i396.9 = fsub contract double %mul.i394.9, %mul6.i395
  %mul10.i397.9 = fmul contract double %mul15.i, %31
  %add.i399.9 = fadd contract double %mul13.i398, %mul10.i397.9
  %sub.i391.9 = fadd contract double %sub.i396.9, -1.000000e+00
  %arrayidx48320.9 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %den, i32 0, i32 9
  %32 = load double, double addrspace(5)* %arrayidx48320.9, align 8, !tbaa !8
  %sub.i388.9 = fsub contract double %32, %sub.i424
  %arrayidx55321.9 = getelementptr inbounds [10 x double], [10 x double] addrspace(5)* %an, i32 0, i32 9
  %33 = load double, double addrspace(5)* %arrayidx55321.9, align 8, !tbaa !8
  %mul.i375.9 = fmul contract double %sub.i388.9, %sub.i388.9
  %add.i377.9 = fadd contract double %mul5.i376, %mul.i375.9
  %mul9.i378.9 = fmul contract double %sub.i388.9, %sub.i391.9
  %mul12.i379.9 = fmul contract double %sub7.i, %add.i399.9
  %add13.i380.9 = fadd contract double %mul12.i379.9, %mul9.i378.9
  %div.i381.9 = fdiv contract double %add13.i380.9, %add.i377.9
  %mul17.i382.9 = fmul contract double %add.i399.9, %sub.i388.9
  %mul20.i383.9 = fmul contract double %sub7.i, %sub.i391.9
  %sub.i384.9 = fsub contract double %mul17.i382.9, %mul20.i383.9
  %div21.i385.9 = fdiv contract double %sub.i384.9, %add.i377.9
  %mul.i367.9 = fmul contract double %33, %div.i381.9
  %mul6.i368.9 = fmul contract double %div21.i385.9, 0.000000e+00
  %sub.i369.9 = fsub contract double %mul.i367.9, %mul6.i368.9
  %mul10.i370.9 = fmul contract double %33, %div21.i385.9
  %mul13.i371.9 = fmul contract double %div.i381.9, 0.000000e+00
  %add.i372.9 = fadd contract double %mul10.i370.9, %mul13.i371.9
  %add.i363.9 = fadd contract double %add.i363.8, %sub.i369.9
  %add7.i364.9 = fadd contract double %add7.i364.8, %add.i372.9
  %mul.i438 = fmul contract double %sub.i453, %sub.i453
  %add.i440 = fadd contract double %mul.i438, %mul5.i439
  %div.i444 = fdiv contract double %add13.i443, %add.i440
  %div21.i448 = fdiv contract double %sub.i447, %add.i440
  %mul.i414 = fmul contract double %5, %add.i363.9
  %mul6.i415 = fmul contract double %6, %add7.i364.9
  %sub.i416 = fsub contract double %mul.i414, %mul6.i415
  %mul10.i417 = fmul contract double %5, %add7.i364.9
  %mul13.i418 = fmul contract double %6, %add.i363.9
  %add.i419 = fadd contract double %mul10.i417, %mul13.i418
  %mul.i406 = fmul contract double %sub.i416, 0.000000e+00
  %mul6.i407 = fmul contract double %add.i419, 8.124330e+01
  %sub.i408 = fsub contract double %mul.i406, %mul6.i407
  %mul10.i409 = fmul contract double %add.i419, 0.000000e+00
  %mul13.i410 = fmul contract double %sub.i416, 8.124330e+01
  %add.i411 = fadd contract double %mul10.i409, %mul13.i410
  %add.i402 = fadd contract double %div.i444, %sub.i408
  %add7.i403 = fadd contract double %div21.i448, %add.i411
  call void @llvm.lifetime.end.p5i8(i64 80, i8 addrspace(5)* %9) #4
  call void @llvm.lifetime.end.p5i8(i64 80, i8 addrspace(5)* %8) #4
  call void @llvm.lifetime.end.p5i8(i64 80, i8 addrspace(5)* %7) #4
  br label %if.end104

if.else:                                          ; preds = %if.end
  %sub.i357 = fsub contract double %mul.i487, %mul4.i488
  %mul10.i358 = fmul contract double %5, %6
  %add.i360 = fadd contract double %mul10.i358, %mul10.i358
  %mul.i349 = fmul contract double %5, 0.000000e+00
  %sub.i350 = fsub contract double %mul.i349, %6
  %mul13.i351 = fmul contract double %6, 0.000000e+00
  %add.i352 = fadd contract double %5, %mul13.i351
  %sub.i346 = fadd contract double %sub.i357, 0xBFD19DC7AFDB7B46
  %mul.i333 = fmul contract double %sub.i346, %sub.i346
  %mul5.i334 = fmul contract double %add.i360, %add.i360
  %add.i335 = fadd contract double %mul5.i334, %mul.i333
  %mul9.i336 = fmul contract double %sub.i346, 0x3FE065C77CDFFF0D
  %mul12.i337 = fmul contract double %add.i360, 0.000000e+00
  %add13.i338 = fadd contract double %mul12.i337, %mul9.i336
  %div.i339 = fdiv contract double %add13.i338, %add.i335
  %mul17.i340 = fmul contract double %sub.i346, 0.000000e+00
  %mul20.i341 = fmul contract double %add.i360, 0x3FE065C77CDFFF0D
  %sub.i342 = fsub contract double %mul17.i340, %mul20.i341
  %div21.i343 = fdiv contract double %sub.i342, %add.i335
  %sub.i330 = fadd contract double %sub.i357, 0xC005CC470A049097
  %mul.i325 = fmul contract double %sub.i330, %sub.i330
  %add.i326 = fadd contract double %mul5.i334, %mul.i325
  %mul9.i = fmul contract double %sub.i330, 0x3FAA80FD3629C600
  %add13.i = fadd contract double %mul12.i337, %mul9.i
  %div.i = fdiv contract double %add13.i, %add.i326
  %mul17.i = fmul contract double %sub.i330, 0.000000e+00
  %mul20.i = fmul contract double %add.i360, 0x3FAA80FD3629C600
  %sub.i327 = fsub contract double %mul17.i, %mul20.i
  %div21.i = fdiv contract double %sub.i327, %add.i326
  %add.i322 = fadd contract double %div.i339, %div.i
  %add7.i = fadd contract double %div21.i343, %div21.i
  %mul.i = fmul contract double %sub.i350, %add.i322
  %mul6.i = fmul contract double %add.i352, %add7.i
  %sub.i = fsub contract double %mul.i, %mul6.i
  %mul10.i = fmul contract double %sub.i350, %add7.i
  %mul13.i = fmul contract double %add.i352, %add.i322
  %add.i = fadd contract double %mul10.i, %mul13.i
  br label %if.end104

if.end104:                                        ; preds = %if.else, %if.then11
  %W.sroa.0.0 = phi double [ %add.i402, %if.then11 ], [ %sub.i, %if.else ]
  %W.sroa.7.0 = phi double [ %add7.i403, %if.then11 ], [ %add.i, %if.else ]
  %arrayidx107317 = getelementptr inbounds double, double addrspace(1)* %outR.coerce, i64 %idxprom
  store double %W.sroa.0.0, double addrspace(1)* %arrayidx107317, align 8, !tbaa !8
  %arrayidx110318 = getelementptr inbounds double, double addrspace(1)* %outI.coerce, i64 %idxprom
  store double %W.sroa.7.0, double addrspace(1)* %arrayidx110318, align 8, !tbaa !8
  br label %cleanup

cleanup:                                          ; preds = %entry, %if.end104
  ret void
}

; Function Attrs: argmemonly nounwind willreturn
declare void @llvm.lifetime.start.p5i8(i64 immarg, i8 addrspace(5)* nocapture) #1

; Function Attrs: argmemonly nounwind willreturn
declare void @llvm.lifetime.end.p5i8(i64 immarg, i8 addrspace(5)* nocapture) #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.x() #2

; Function Attrs: nounwind readnone speculatable willreturn
declare align 4 i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr() #2

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.x() #2

; Function Attrs: convergent nounwind
declare hidden double @__ocml_sqrt_f64(double) local_unnamed_addr #3

; Function Attrs: convergent nounwind
declare hidden double @__ocml_cos_f64(double) local_unnamed_addr #3

; Function Attrs: convergent nounwind
declare hidden double @__ocml_sin_f64(double) local_unnamed_addr #3

; Function Attrs: argmemonly nounwind willreturn
declare void @llvm.memcpy.p5i8.p4i8.i64(i8 addrspace(5)* noalias nocapture writeonly, i8 addrspace(4)* noalias nocapture readonly, i64, i1 immarg) #1

attributes #0 = { convergent norecurse nounwind "amdgpu-flat-work-group-size"="1,256" "amdgpu-implicitarg-num-bytes"="56" "correctly-rounded-divide-sqrt-fp-math"="false" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "uniform-work-group-size"="true" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #1 = { argmemonly nounwind willreturn }
attributes #2 = { nounwind readnone speculatable willreturn }
attributes #3 = { convergent nounwind "correctly-rounded-divide-sqrt-fp-math"="false" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "no-infs-fp-math"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #4 = { nounwind }
attributes #5 = { convergent nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"PIC Level", i32 1}
!2 = !{!"clang version 12.0.0 (https://github.com/charitha22/cgo22ae-darm-code.git e9bc0540325ad9806313d34e84fc901496fd8be6)"}
!3 = !{!4, !4, i64 0}
!4 = !{!"short", !5, i64 0}
!5 = !{!"omnipotent char", !6, i64 0}
!6 = !{!"Simple C++ TBAA"}
!7 = !{i32 0, i32 1024}
!8 = !{!9, !9, i64 0}
!9 = !{!"double", !5, i64 0}
