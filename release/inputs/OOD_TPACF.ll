; ModuleID = '/data/home/chh/darm-amdgpu-dag-b2b-eval/expanded_oos/src_ir/tpacf.raw.ll'
source_filename = "/data/home/chh/darm-amdgpu-dag-b2b-eval/expanded_oos/src_ir/tpacf.hip"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

%struct.double3 = type { double, double, double }
%struct.cartesian.coerce = type { double addrspace(1)*, double addrspace(1)*, double addrspace(1)*, i32 addrspace(1)* }
%struct.cartesian.coerce.0 = type { double addrspace(1)*, double addrspace(1)*, double addrspace(1)*, i32 addrspace(1)* }
%struct.cartesian.coerce.1 = type { double addrspace(1)*, double addrspace(1)*, double addrspace(1)*, i32 addrspace(1)* }

@binbounds = protected local_unnamed_addr addrspace(4) externally_initialized global [63 x double] zeroinitializer, align 16
@sdata = external hidden local_unnamed_addr addrspace(3) global [0 x %struct.double3], align 8

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @ACFKernelSymm(%struct.cartesian.coerce %g_idata1.coerce, i32 addrspace(1)* nocapture %g_odata.coerce) local_unnamed_addr #0 {
entry:
  %0 = extractvalue %struct.cartesian.coerce %g_idata1.coerce, 0
  %1 = extractvalue %struct.cartesian.coerce %g_idata1.coerce, 1
  %2 = extractvalue %struct.cartesian.coerce %g_idata1.coerce, 2
  %3 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %shl = shl i32 %3, 7
  %4 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !3
  %add = add i32 %shl, %4
  %5 = tail call i32 @llvm.amdgcn.workgroup.id.y() #3
  %cmp = icmp ult i32 %3, %5
  br i1 %cmp, label %if.then, label %if.else

if.then:                                          ; preds = %entry
  %shl8 = shl i32 %5, 19
  %add9 = add nsw i32 %add, %shl8
  br label %for.body

for.body:                                         ; preds = %for.body, %if.then
  %i.0895 = phi i32 [ 0, %if.then ], [ %add13, %for.body ]
  %shl11 = shl nuw nsw i32 %i.0895, 12
  %add12 = add nsw i32 %add9, %shl11
  %idxprom = sext i32 %add12 to i64
  %arrayidx892 = getelementptr inbounds i32, i32 addrspace(1)* %g_odata.coerce, i64 %idxprom
  store i32 2088533116, i32 addrspace(1)* %arrayidx892, align 4, !tbaa !4
  %add13 = add nuw nsw i32 %i.0895, 4
  %cmp10 = icmp ult i32 %i.0895, 124
  br i1 %cmp10, label %for.body, label %if.end617, !llvm.loop !8

if.else:                                          ; preds = %entry
  %shl5 = shl i32 %5, 7
  %cmp16 = icmp ugt i32 %3, %5
  %idxprom18 = sext i32 %add to i64
  %arrayidx19 = getelementptr inbounds double, double addrspace(1)* %0, i64 %idxprom18
  %6 = load double, double addrspace(1)* %arrayidx19, align 8, !tbaa !10
  %arrayidx22 = getelementptr inbounds double, double addrspace(1)* %1, i64 %idxprom18
  %7 = load double, double addrspace(1)* %arrayidx22, align 8, !tbaa !10
  %arrayidx25 = getelementptr inbounds double, double addrspace(1)* %2, i64 %idxprom18
  %8 = load double, double addrspace(1)* %arrayidx25, align 8, !tbaa !10
  %add29 = add i32 %shl5, %4
  %idxprom30 = zext i32 %add29 to i64
  %arrayidx31 = getelementptr inbounds double, double addrspace(1)* %0, i64 %idxprom30
  %9 = bitcast double addrspace(1)* %arrayidx31 to i64 addrspace(1)*
  %10 = load i64, i64 addrspace(1)* %9, align 8, !tbaa !10
  %arrayidx34887 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %4
  %11 = bitcast %struct.double3 addrspace(3)* %arrayidx34887 to i64 addrspace(3)*
  store i64 %10, i64 addrspace(3)* %11, align 8, !tbaa !12
  %arrayidx40 = getelementptr inbounds double, double addrspace(1)* %1, i64 %idxprom30
  %12 = bitcast double addrspace(1)* %arrayidx40 to i64 addrspace(1)*
  %13 = load i64, i64 addrspace(1)* %12, align 8, !tbaa !10
  %y44 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %4, i32 1
  %14 = bitcast double addrspace(3)* %y44 to i64 addrspace(3)*
  store i64 %13, i64 addrspace(3)* %14, align 8, !tbaa !14
  %arrayidx49 = getelementptr inbounds double, double addrspace(1)* %2, i64 %idxprom30
  %15 = bitcast double addrspace(1)* %arrayidx49 to i64 addrspace(1)*
  %16 = load i64, i64 addrspace(1)* %15, align 8, !tbaa !10
  %z53 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %4, i32 2
  %17 = bitcast double addrspace(3)* %z53 to i64 addrspace(3)*
  store i64 %16, i64 addrspace(3)* %17, align 8, !tbaa !15
  fence release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence acquire
  %shl54 = shl i32 %5, 19
  %add55 = add nsw i32 %add, %shl54
  %18 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 30), align 16
  %19 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 29), align 8
  %20 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 28), align 16
  %21 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 27), align 8
  %22 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 26), align 16
  %23 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 25), align 8
  %24 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 24), align 16
  %25 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 23), align 8
  %26 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 22), align 16
  %27 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 21), align 8
  %28 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 20), align 16
  %29 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 19), align 8
  %30 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 18), align 16
  %31 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 17), align 8
  %32 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 16), align 16
  %33 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 15), align 8
  %34 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 14), align 16
  %35 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 13), align 8
  %36 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 12), align 16
  %37 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 11), align 8
  %38 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 10), align 16
  %39 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 9), align 8
  %40 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 8), align 16
  %41 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 7), align 8
  %42 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 6), align 16
  %43 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 5), align 8
  %44 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 4), align 16
  %45 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 3), align 8
  %46 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 2), align 16
  %47 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 1), align 8
  %48 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 0), align 16
  %49 = insertelement <2 x double> undef, double %7, i32 0
  %50 = insertelement <2 x double> %49, double %8, i32 1
  br i1 %cmp16, label %for.cond62.preheader, label %for.cond359.preheader

for.cond62.preheader:                             ; preds = %if.else, %for.cond.cleanup64
  %i56.0899 = phi i32 [ %add305, %for.cond.cleanup64 ], [ 0, %if.else ]
  br label %for.body65

for.cond.cleanup64:                               ; preds = %for.inc298
  %shl300 = shl i32 %i56.0899, 12
  %add301 = add nsw i32 %shl300, %add55
  %idxprom302 = sext i32 %add301 to i64
  %arrayidx303890 = getelementptr inbounds i32, i32 addrspace(1)* %g_odata.coerce, i64 %idxprom302
  store i32 %temp2.1, i32 addrspace(1)* %arrayidx303890, align 4, !tbaa !4
  %add305 = add nuw nsw i32 %i56.0899, 4
  %cmp58 = icmp ult i32 %i56.0899, 124
  br i1 %cmp58, label %for.cond62.preheader, label %if.end617, !llvm.loop !16

for.body65:                                       ; preds = %for.inc298, %for.cond62.preheader
  %temp2.0898 = phi i32 [ 0, %for.cond62.preheader ], [ %temp2.1, %for.inc298 ]
  %j.0896 = phi i32 [ 0, %for.cond62.preheader ], [ %inc, %for.inc298 ]
  %add66 = add nuw nsw i32 %j.0896, %i56.0899
  %vec2.sroa.0.0..sroa_idx = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %add66, i32 0
  %vec2.sroa.0.0.copyload = load double, double addrspace(3)* %vec2.sroa.0.0..sroa_idx, align 8, !tbaa.struct !17
  %vec2.sroa.4.0..sroa_idx773 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %add66, i32 1
  %51 = bitcast double addrspace(3)* %vec2.sroa.4.0..sroa_idx773 to <2 x double> addrspace(3)*
  %52 = load <2 x double>, <2 x double> addrspace(3)* %51, align 8
  %mul = fmul double %6, %vec2.sroa.0.0.copyload
  %53 = fmul <2 x double> %50, %52
  %54 = extractelement <2 x double> %53, i32 0
  %add74 = fadd double %mul, %54
  %55 = extractelement <2 x double> %53, i32 1
  %add78 = fadd double %55, %add74
  %cmp79 = fcmp olt double %add78, %18
  br i1 %cmp79, label %if.then80, label %if.else84

if.then80:                                        ; preds = %for.body65
  %shl81 = shl nuw nsw i32 %j.0896, 3
  %shl82 = shl nuw nsw i32 124, %shl81
  %add83 = add i32 %shl82, %temp2.0898
  br label %for.inc298

if.else84:                                        ; preds = %for.body65
  %cmp85 = fcmp olt double %add78, %19
  br i1 %cmp85, label %if.then86, label %if.else90

if.then86:                                        ; preds = %if.else84
  %shl87 = shl nuw nsw i32 %j.0896, 3
  %shl88 = shl nuw nsw i32 120, %shl87
  %add89 = add i32 %shl88, %temp2.0898
  br label %for.inc298

if.else90:                                        ; preds = %if.else84
  %cmp91 = fcmp olt double %add78, %20
  br i1 %cmp91, label %if.then92, label %if.else96

if.then92:                                        ; preds = %if.else90
  %shl93 = shl nuw nsw i32 %j.0896, 3
  %shl94 = shl nuw nsw i32 116, %shl93
  %add95 = add i32 %shl94, %temp2.0898
  br label %for.inc298

if.else96:                                        ; preds = %if.else90
  %cmp97 = fcmp olt double %add78, %21
  br i1 %cmp97, label %if.then98, label %if.else102

if.then98:                                        ; preds = %if.else96
  %shl99 = shl nuw nsw i32 %j.0896, 3
  %shl100 = shl nuw nsw i32 112, %shl99
  %add101 = add i32 %shl100, %temp2.0898
  br label %for.inc298

if.else102:                                       ; preds = %if.else96
  %cmp103 = fcmp olt double %add78, %22
  br i1 %cmp103, label %if.then104, label %if.else108

if.then104:                                       ; preds = %if.else102
  %shl105 = shl nuw nsw i32 %j.0896, 3
  %shl106 = shl nuw nsw i32 108, %shl105
  %add107 = add i32 %shl106, %temp2.0898
  br label %for.inc298

if.else108:                                       ; preds = %if.else102
  %cmp109 = fcmp olt double %add78, %23
  br i1 %cmp109, label %if.then110, label %if.else114

if.then110:                                       ; preds = %if.else108
  %shl111 = shl nuw nsw i32 %j.0896, 3
  %shl112 = shl nuw nsw i32 104, %shl111
  %add113 = add i32 %shl112, %temp2.0898
  br label %for.inc298

if.else114:                                       ; preds = %if.else108
  %cmp115 = fcmp olt double %add78, %24
  br i1 %cmp115, label %if.then116, label %if.else120

if.then116:                                       ; preds = %if.else114
  %shl117 = shl nuw nsw i32 %j.0896, 3
  %shl118 = shl nuw nsw i32 100, %shl117
  %add119 = add i32 %shl118, %temp2.0898
  br label %for.inc298

if.else120:                                       ; preds = %if.else114
  %cmp121 = fcmp olt double %add78, %25
  br i1 %cmp121, label %if.then122, label %if.else126

if.then122:                                       ; preds = %if.else120
  %shl123 = shl nuw nsw i32 %j.0896, 3
  %shl124 = shl nuw nsw i32 96, %shl123
  %add125 = add i32 %shl124, %temp2.0898
  br label %for.inc298

if.else126:                                       ; preds = %if.else120
  %cmp127 = fcmp olt double %add78, %26
  br i1 %cmp127, label %if.then128, label %if.else132

if.then128:                                       ; preds = %if.else126
  %shl129 = shl nuw nsw i32 %j.0896, 3
  %shl130 = shl nuw nsw i32 92, %shl129
  %add131 = add i32 %shl130, %temp2.0898
  br label %for.inc298

if.else132:                                       ; preds = %if.else126
  %cmp133 = fcmp olt double %add78, %27
  br i1 %cmp133, label %if.then134, label %if.else138

if.then134:                                       ; preds = %if.else132
  %shl135 = shl nuw nsw i32 %j.0896, 3
  %shl136 = shl nuw nsw i32 88, %shl135
  %add137 = add i32 %shl136, %temp2.0898
  br label %for.inc298

if.else138:                                       ; preds = %if.else132
  %cmp139 = fcmp olt double %add78, %28
  br i1 %cmp139, label %if.then140, label %if.else144

if.then140:                                       ; preds = %if.else138
  %shl141 = shl nuw nsw i32 %j.0896, 3
  %shl142 = shl nuw nsw i32 84, %shl141
  %add143 = add i32 %shl142, %temp2.0898
  br label %for.inc298

if.else144:                                       ; preds = %if.else138
  %cmp145 = fcmp olt double %add78, %29
  br i1 %cmp145, label %if.then146, label %if.else150

if.then146:                                       ; preds = %if.else144
  %shl147 = shl nuw nsw i32 %j.0896, 3
  %shl148 = shl nuw nsw i32 80, %shl147
  %add149 = add i32 %shl148, %temp2.0898
  br label %for.inc298

if.else150:                                       ; preds = %if.else144
  %cmp151 = fcmp olt double %add78, %30
  br i1 %cmp151, label %if.then152, label %if.else156

if.then152:                                       ; preds = %if.else150
  %shl153 = shl nuw nsw i32 %j.0896, 3
  %shl154 = shl nuw nsw i32 76, %shl153
  %add155 = add i32 %shl154, %temp2.0898
  br label %for.inc298

if.else156:                                       ; preds = %if.else150
  %cmp157 = fcmp olt double %add78, %31
  br i1 %cmp157, label %if.then158, label %if.else162

if.then158:                                       ; preds = %if.else156
  %shl159 = shl nuw nsw i32 %j.0896, 3
  %shl160 = shl nuw nsw i32 72, %shl159
  %add161 = add i32 %shl160, %temp2.0898
  br label %for.inc298

if.else162:                                       ; preds = %if.else156
  %cmp163 = fcmp olt double %add78, %32
  br i1 %cmp163, label %if.then164, label %if.else168

if.then164:                                       ; preds = %if.else162
  %shl165 = shl nuw nsw i32 %j.0896, 3
  %shl166 = shl nuw nsw i32 68, %shl165
  %add167 = add i32 %shl166, %temp2.0898
  br label %for.inc298

if.else168:                                       ; preds = %if.else162
  %cmp169 = fcmp olt double %add78, %33
  br i1 %cmp169, label %if.then170, label %if.else174

if.then170:                                       ; preds = %if.else168
  %shl171 = shl nuw nsw i32 %j.0896, 3
  %shl172 = shl nuw nsw i32 64, %shl171
  %add173 = add i32 %shl172, %temp2.0898
  br label %for.inc298

if.else174:                                       ; preds = %if.else168
  %cmp175 = fcmp olt double %add78, %34
  br i1 %cmp175, label %if.then176, label %if.else180

if.then176:                                       ; preds = %if.else174
  %shl177 = shl nuw nsw i32 %j.0896, 3
  %shl178 = shl nuw nsw i32 60, %shl177
  %add179 = add i32 %shl178, %temp2.0898
  br label %for.inc298

if.else180:                                       ; preds = %if.else174
  %cmp181 = fcmp olt double %add78, %35
  br i1 %cmp181, label %if.then182, label %if.else186

if.then182:                                       ; preds = %if.else180
  %shl183 = shl nuw nsw i32 %j.0896, 3
  %shl184 = shl nuw nsw i32 56, %shl183
  %add185 = add i32 %shl184, %temp2.0898
  br label %for.inc298

if.else186:                                       ; preds = %if.else180
  %cmp187 = fcmp olt double %add78, %36
  br i1 %cmp187, label %if.then188, label %if.else192

if.then188:                                       ; preds = %if.else186
  %shl189 = shl nuw nsw i32 %j.0896, 3
  %shl190 = shl nuw nsw i32 52, %shl189
  %add191 = add i32 %shl190, %temp2.0898
  br label %for.inc298

if.else192:                                       ; preds = %if.else186
  %cmp193 = fcmp olt double %add78, %37
  br i1 %cmp193, label %if.then194, label %if.else198

if.then194:                                       ; preds = %if.else192
  %shl195 = shl nuw nsw i32 %j.0896, 3
  %shl196 = shl nuw nsw i32 48, %shl195
  %add197 = add i32 %shl196, %temp2.0898
  br label %for.inc298

if.else198:                                       ; preds = %if.else192
  %cmp199 = fcmp olt double %add78, %38
  br i1 %cmp199, label %if.then200, label %if.else204

if.then200:                                       ; preds = %if.else198
  %shl201 = shl nuw nsw i32 %j.0896, 3
  %shl202 = shl nuw nsw i32 44, %shl201
  %add203 = add i32 %shl202, %temp2.0898
  br label %for.inc298

if.else204:                                       ; preds = %if.else198
  %cmp205 = fcmp olt double %add78, %39
  br i1 %cmp205, label %if.then206, label %if.else210

if.then206:                                       ; preds = %if.else204
  %shl207 = shl nuw nsw i32 %j.0896, 3
  %shl208 = shl nuw nsw i32 40, %shl207
  %add209 = add i32 %shl208, %temp2.0898
  br label %for.inc298

if.else210:                                       ; preds = %if.else204
  %cmp211 = fcmp olt double %add78, %40
  br i1 %cmp211, label %if.then212, label %if.else216

if.then212:                                       ; preds = %if.else210
  %shl213 = shl nuw nsw i32 %j.0896, 3
  %shl214 = shl nuw nsw i32 36, %shl213
  %add215 = add i32 %shl214, %temp2.0898
  br label %for.inc298

if.else216:                                       ; preds = %if.else210
  %cmp217 = fcmp olt double %add78, %41
  br i1 %cmp217, label %if.then218, label %if.else222

if.then218:                                       ; preds = %if.else216
  %shl219 = shl nuw nsw i32 %j.0896, 3
  %shl220 = shl nuw nsw i32 32, %shl219
  %add221 = add i32 %shl220, %temp2.0898
  br label %for.inc298

if.else222:                                       ; preds = %if.else216
  %cmp223 = fcmp olt double %add78, %42
  br i1 %cmp223, label %if.then224, label %if.else228

if.then224:                                       ; preds = %if.else222
  %shl225 = shl nuw nsw i32 %j.0896, 3
  %shl226 = shl nuw nsw i32 28, %shl225
  %add227 = add i32 %shl226, %temp2.0898
  br label %for.inc298

if.else228:                                       ; preds = %if.else222
  %cmp229 = fcmp olt double %add78, %43
  br i1 %cmp229, label %if.then230, label %if.else234

if.then230:                                       ; preds = %if.else228
  %shl231 = shl nuw nsw i32 %j.0896, 3
  %shl232 = shl nuw nsw i32 24, %shl231
  %add233 = add i32 %shl232, %temp2.0898
  br label %for.inc298

if.else234:                                       ; preds = %if.else228
  %cmp235 = fcmp olt double %add78, %44
  br i1 %cmp235, label %if.then236, label %if.else240

if.then236:                                       ; preds = %if.else234
  %shl237 = shl nuw nsw i32 %j.0896, 3
  %shl238 = shl nuw nsw i32 20, %shl237
  %add239 = add i32 %shl238, %temp2.0898
  br label %for.inc298

if.else240:                                       ; preds = %if.else234
  %cmp241 = fcmp olt double %add78, %45
  br i1 %cmp241, label %if.then242, label %if.else246

if.then242:                                       ; preds = %if.else240
  %shl243 = shl nuw nsw i32 %j.0896, 3
  %shl244 = shl nuw nsw i32 16, %shl243
  %add245 = add i32 %shl244, %temp2.0898
  br label %for.inc298

if.else246:                                       ; preds = %if.else240
  %cmp247 = fcmp olt double %add78, %46
  br i1 %cmp247, label %if.then248, label %if.else252

if.then248:                                       ; preds = %if.else246
  %shl249 = shl nuw nsw i32 %j.0896, 3
  %shl250 = shl nuw nsw i32 12, %shl249
  %add251 = add i32 %shl250, %temp2.0898
  br label %for.inc298

if.else252:                                       ; preds = %if.else246
  %cmp253 = fcmp olt double %add78, %47
  br i1 %cmp253, label %if.then254, label %if.else258

if.then254:                                       ; preds = %if.else252
  %shl255 = shl nuw nsw i32 %j.0896, 3
  %shl256 = shl nuw nsw i32 8, %shl255
  %add257 = add i32 %shl256, %temp2.0898
  br label %for.inc298

if.else258:                                       ; preds = %if.else252
  %cmp259 = fcmp olt double %add78, %48
  br i1 %cmp259, label %if.then260, label %for.inc298

if.then260:                                       ; preds = %if.else258
  %shl261 = shl nuw nsw i32 %j.0896, 3
  %shl262 = shl nuw nsw i32 4, %shl261
  %add263 = add i32 %shl262, %temp2.0898
  br label %for.inc298

for.inc298:                                       ; preds = %if.then260, %if.else258, %if.then254, %if.then248, %if.then242, %if.then236, %if.then230, %if.then224, %if.then218, %if.then212, %if.then206, %if.then200, %if.then194, %if.then188, %if.then182, %if.then176, %if.then170, %if.then164, %if.then158, %if.then152, %if.then146, %if.then140, %if.then134, %if.then128, %if.then122, %if.then116, %if.then110, %if.then104, %if.then98, %if.then92, %if.then86, %if.then80
  %temp2.1 = phi i32 [ %add83, %if.then80 ], [ %add89, %if.then86 ], [ %add95, %if.then92 ], [ %add101, %if.then98 ], [ %add107, %if.then104 ], [ %add113, %if.then110 ], [ %add119, %if.then116 ], [ %add125, %if.then122 ], [ %add131, %if.then128 ], [ %add137, %if.then134 ], [ %add143, %if.then140 ], [ %add149, %if.then146 ], [ %add155, %if.then152 ], [ %add161, %if.then158 ], [ %add167, %if.then164 ], [ %add173, %if.then170 ], [ %add179, %if.then176 ], [ %add185, %if.then182 ], [ %add191, %if.then188 ], [ %add197, %if.then194 ], [ %add203, %if.then200 ], [ %add209, %if.then206 ], [ %add215, %if.then212 ], [ %add221, %if.then218 ], [ %add227, %if.then224 ], [ %add233, %if.then230 ], [ %add239, %if.then236 ], [ %add245, %if.then242 ], [ %add251, %if.then248 ], [ %add257, %if.then254 ], [ %add263, %if.then260 ], [ %temp2.0898, %if.else258 ]
  %inc = add nuw nsw i32 %j.0896, 1
  %exitcond.not = icmp eq i32 %inc, 4
  br i1 %exitcond.not, label %for.cond.cleanup64, label %for.body65, !llvm.loop !18

for.cond359.preheader:                            ; preds = %if.else, %for.cond.cleanup361
  %i353.0903 = phi i32 [ %add614, %for.cond.cleanup361 ], [ 0, %if.else ]
  br label %for.body362

for.cond.cleanup361:                              ; preds = %for.inc606
  %shl609 = shl i32 %i353.0903, 12
  %add610 = add nsw i32 %shl609, %add55
  %idxprom611 = sext i32 %add610 to i64
  %arrayidx612885 = getelementptr inbounds i32, i32 addrspace(1)* %g_odata.coerce, i64 %idxprom611
  store i32 %temp2309.1, i32 addrspace(1)* %arrayidx612885, align 4, !tbaa !4
  %add614 = add nuw nsw i32 %i353.0903, 4
  %cmp355 = icmp ult i32 %i353.0903, 124
  br i1 %cmp355, label %for.cond359.preheader, label %if.end617, !llvm.loop !19

for.body362:                                      ; preds = %for.inc606, %for.cond359.preheader
  %j358.0901 = phi i32 [ 0, %for.cond359.preheader ], [ %inc607, %for.inc606 ]
  %temp2309.0900 = phi i32 [ 0, %for.cond359.preheader ], [ %temp2309.1, %for.inc606 ]
  %add364 = add nuw nsw i32 %j358.0901, %i353.0903
  %cmp365.not = icmp ugt i32 %4, %add364
  br i1 %cmp365.not, label %if.else370, label %if.then366

if.then366:                                       ; preds = %for.body362
  %shl367 = shl nuw nsw i32 %j358.0901, 3
  %shl368 = shl nuw nsw i32 124, %shl367
  %add369 = add i32 %shl368, %temp2309.0900
  br label %for.inc606

if.else370:                                       ; preds = %for.body362
  %vec2311.sroa.0.0..sroa_idx = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %add364, i32 0
  %vec2311.sroa.0.0.copyload = load double, double addrspace(3)* %vec2311.sroa.0.0..sroa_idx, align 8, !tbaa.struct !17
  %vec2311.sroa.4.0..sroa_idx661 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %add364, i32 1
  %56 = bitcast double addrspace(3)* %vec2311.sroa.4.0..sroa_idx661 to <2 x double> addrspace(3)*
  %57 = load <2 x double>, <2 x double> addrspace(3)* %56, align 8
  %mul376 = fmul double %6, %vec2311.sroa.0.0.copyload
  %58 = fmul <2 x double> %50, %57
  %59 = extractelement <2 x double> %58, i32 0
  %add380 = fadd double %mul376, %59
  %60 = extractelement <2 x double> %58, i32 1
  %add384 = fadd double %60, %add380
  %cmp385 = fcmp olt double %add384, %18
  br i1 %cmp385, label %if.then386, label %if.else390

if.then386:                                       ; preds = %if.else370
  %shl387 = shl nuw nsw i32 %j358.0901, 3
  %shl388 = shl nuw nsw i32 124, %shl387
  %add389 = add i32 %shl388, %temp2309.0900
  br label %for.inc606

if.else390:                                       ; preds = %if.else370
  %cmp391 = fcmp olt double %add384, %19
  br i1 %cmp391, label %if.then392, label %if.else396

if.then392:                                       ; preds = %if.else390
  %shl393 = shl nuw nsw i32 %j358.0901, 3
  %shl394 = shl nuw nsw i32 120, %shl393
  %add395 = add i32 %shl394, %temp2309.0900
  br label %for.inc606

if.else396:                                       ; preds = %if.else390
  %cmp397 = fcmp olt double %add384, %20
  br i1 %cmp397, label %if.then398, label %if.else402

if.then398:                                       ; preds = %if.else396
  %shl399 = shl nuw nsw i32 %j358.0901, 3
  %shl400 = shl nuw nsw i32 116, %shl399
  %add401 = add i32 %shl400, %temp2309.0900
  br label %for.inc606

if.else402:                                       ; preds = %if.else396
  %cmp403 = fcmp olt double %add384, %21
  br i1 %cmp403, label %if.then404, label %if.else408

if.then404:                                       ; preds = %if.else402
  %shl405 = shl nuw nsw i32 %j358.0901, 3
  %shl406 = shl nuw nsw i32 112, %shl405
  %add407 = add i32 %shl406, %temp2309.0900
  br label %for.inc606

if.else408:                                       ; preds = %if.else402
  %cmp409 = fcmp olt double %add384, %22
  br i1 %cmp409, label %if.then410, label %if.else414

if.then410:                                       ; preds = %if.else408
  %shl411 = shl nuw nsw i32 %j358.0901, 3
  %shl412 = shl nuw nsw i32 108, %shl411
  %add413 = add i32 %shl412, %temp2309.0900
  br label %for.inc606

if.else414:                                       ; preds = %if.else408
  %cmp415 = fcmp olt double %add384, %23
  br i1 %cmp415, label %if.then416, label %if.else420

if.then416:                                       ; preds = %if.else414
  %shl417 = shl nuw nsw i32 %j358.0901, 3
  %shl418 = shl nuw nsw i32 104, %shl417
  %add419 = add i32 %shl418, %temp2309.0900
  br label %for.inc606

if.else420:                                       ; preds = %if.else414
  %cmp421 = fcmp olt double %add384, %24
  br i1 %cmp421, label %if.then422, label %if.else426

if.then422:                                       ; preds = %if.else420
  %shl423 = shl nuw nsw i32 %j358.0901, 3
  %shl424 = shl nuw nsw i32 100, %shl423
  %add425 = add i32 %shl424, %temp2309.0900
  br label %for.inc606

if.else426:                                       ; preds = %if.else420
  %cmp427 = fcmp olt double %add384, %25
  br i1 %cmp427, label %if.then428, label %if.else432

if.then428:                                       ; preds = %if.else426
  %shl429 = shl nuw nsw i32 %j358.0901, 3
  %shl430 = shl nuw nsw i32 96, %shl429
  %add431 = add i32 %shl430, %temp2309.0900
  br label %for.inc606

if.else432:                                       ; preds = %if.else426
  %cmp433 = fcmp olt double %add384, %26
  br i1 %cmp433, label %if.then434, label %if.else438

if.then434:                                       ; preds = %if.else432
  %shl435 = shl nuw nsw i32 %j358.0901, 3
  %shl436 = shl nuw nsw i32 92, %shl435
  %add437 = add i32 %shl436, %temp2309.0900
  br label %for.inc606

if.else438:                                       ; preds = %if.else432
  %cmp439 = fcmp olt double %add384, %27
  br i1 %cmp439, label %if.then440, label %if.else444

if.then440:                                       ; preds = %if.else438
  %shl441 = shl nuw nsw i32 %j358.0901, 3
  %shl442 = shl nuw nsw i32 88, %shl441
  %add443 = add i32 %shl442, %temp2309.0900
  br label %for.inc606

if.else444:                                       ; preds = %if.else438
  %cmp445 = fcmp olt double %add384, %28
  br i1 %cmp445, label %if.then446, label %if.else450

if.then446:                                       ; preds = %if.else444
  %shl447 = shl nuw nsw i32 %j358.0901, 3
  %shl448 = shl nuw nsw i32 84, %shl447
  %add449 = add i32 %shl448, %temp2309.0900
  br label %for.inc606

if.else450:                                       ; preds = %if.else444
  %cmp451 = fcmp olt double %add384, %29
  br i1 %cmp451, label %if.then452, label %if.else456

if.then452:                                       ; preds = %if.else450
  %shl453 = shl nuw nsw i32 %j358.0901, 3
  %shl454 = shl nuw nsw i32 80, %shl453
  %add455 = add i32 %shl454, %temp2309.0900
  br label %for.inc606

if.else456:                                       ; preds = %if.else450
  %cmp457 = fcmp olt double %add384, %30
  br i1 %cmp457, label %if.then458, label %if.else462

if.then458:                                       ; preds = %if.else456
  %shl459 = shl nuw nsw i32 %j358.0901, 3
  %shl460 = shl nuw nsw i32 76, %shl459
  %add461 = add i32 %shl460, %temp2309.0900
  br label %for.inc606

if.else462:                                       ; preds = %if.else456
  %cmp463 = fcmp olt double %add384, %31
  br i1 %cmp463, label %if.then464, label %if.else468

if.then464:                                       ; preds = %if.else462
  %shl465 = shl nuw nsw i32 %j358.0901, 3
  %shl466 = shl nuw nsw i32 72, %shl465
  %add467 = add i32 %shl466, %temp2309.0900
  br label %for.inc606

if.else468:                                       ; preds = %if.else462
  %cmp469 = fcmp olt double %add384, %32
  br i1 %cmp469, label %if.then470, label %if.else474

if.then470:                                       ; preds = %if.else468
  %shl471 = shl nuw nsw i32 %j358.0901, 3
  %shl472 = shl nuw nsw i32 68, %shl471
  %add473 = add i32 %shl472, %temp2309.0900
  br label %for.inc606

if.else474:                                       ; preds = %if.else468
  %cmp475 = fcmp olt double %add384, %33
  br i1 %cmp475, label %if.then476, label %if.else480

if.then476:                                       ; preds = %if.else474
  %shl477 = shl nuw nsw i32 %j358.0901, 3
  %shl478 = shl nuw nsw i32 64, %shl477
  %add479 = add i32 %shl478, %temp2309.0900
  br label %for.inc606

if.else480:                                       ; preds = %if.else474
  %cmp481 = fcmp olt double %add384, %34
  br i1 %cmp481, label %if.then482, label %if.else486

if.then482:                                       ; preds = %if.else480
  %shl483 = shl nuw nsw i32 %j358.0901, 3
  %shl484 = shl nuw nsw i32 60, %shl483
  %add485 = add i32 %shl484, %temp2309.0900
  br label %for.inc606

if.else486:                                       ; preds = %if.else480
  %cmp487 = fcmp olt double %add384, %35
  br i1 %cmp487, label %if.then488, label %if.else492

if.then488:                                       ; preds = %if.else486
  %shl489 = shl nuw nsw i32 %j358.0901, 3
  %shl490 = shl nuw nsw i32 56, %shl489
  %add491 = add i32 %shl490, %temp2309.0900
  br label %for.inc606

if.else492:                                       ; preds = %if.else486
  %cmp493 = fcmp olt double %add384, %36
  br i1 %cmp493, label %if.then494, label %if.else498

if.then494:                                       ; preds = %if.else492
  %shl495 = shl nuw nsw i32 %j358.0901, 3
  %shl496 = shl nuw nsw i32 52, %shl495
  %add497 = add i32 %shl496, %temp2309.0900
  br label %for.inc606

if.else498:                                       ; preds = %if.else492
  %cmp499 = fcmp olt double %add384, %37
  br i1 %cmp499, label %if.then500, label %if.else504

if.then500:                                       ; preds = %if.else498
  %shl501 = shl nuw nsw i32 %j358.0901, 3
  %shl502 = shl nuw nsw i32 48, %shl501
  %add503 = add i32 %shl502, %temp2309.0900
  br label %for.inc606

if.else504:                                       ; preds = %if.else498
  %cmp505 = fcmp olt double %add384, %38
  br i1 %cmp505, label %if.then506, label %if.else510

if.then506:                                       ; preds = %if.else504
  %shl507 = shl nuw nsw i32 %j358.0901, 3
  %shl508 = shl nuw nsw i32 44, %shl507
  %add509 = add i32 %shl508, %temp2309.0900
  br label %for.inc606

if.else510:                                       ; preds = %if.else504
  %cmp511 = fcmp olt double %add384, %39
  br i1 %cmp511, label %if.then512, label %if.else516

if.then512:                                       ; preds = %if.else510
  %shl513 = shl nuw nsw i32 %j358.0901, 3
  %shl514 = shl nuw nsw i32 40, %shl513
  %add515 = add i32 %shl514, %temp2309.0900
  br label %for.inc606

if.else516:                                       ; preds = %if.else510
  %cmp517 = fcmp olt double %add384, %40
  br i1 %cmp517, label %if.then518, label %if.else522

if.then518:                                       ; preds = %if.else516
  %shl519 = shl nuw nsw i32 %j358.0901, 3
  %shl520 = shl nuw nsw i32 36, %shl519
  %add521 = add i32 %shl520, %temp2309.0900
  br label %for.inc606

if.else522:                                       ; preds = %if.else516
  %cmp523 = fcmp olt double %add384, %41
  br i1 %cmp523, label %if.then524, label %if.else528

if.then524:                                       ; preds = %if.else522
  %shl525 = shl nuw nsw i32 %j358.0901, 3
  %shl526 = shl nuw nsw i32 32, %shl525
  %add527 = add i32 %shl526, %temp2309.0900
  br label %for.inc606

if.else528:                                       ; preds = %if.else522
  %cmp529 = fcmp olt double %add384, %42
  br i1 %cmp529, label %if.then530, label %if.else534

if.then530:                                       ; preds = %if.else528
  %shl531 = shl nuw nsw i32 %j358.0901, 3
  %shl532 = shl nuw nsw i32 28, %shl531
  %add533 = add i32 %shl532, %temp2309.0900
  br label %for.inc606

if.else534:                                       ; preds = %if.else528
  %cmp535 = fcmp olt double %add384, %43
  br i1 %cmp535, label %if.then536, label %if.else540

if.then536:                                       ; preds = %if.else534
  %shl537 = shl nuw nsw i32 %j358.0901, 3
  %shl538 = shl nuw nsw i32 24, %shl537
  %add539 = add i32 %shl538, %temp2309.0900
  br label %for.inc606

if.else540:                                       ; preds = %if.else534
  %cmp541 = fcmp olt double %add384, %44
  br i1 %cmp541, label %if.then542, label %if.else546

if.then542:                                       ; preds = %if.else540
  %shl543 = shl nuw nsw i32 %j358.0901, 3
  %shl544 = shl nuw nsw i32 20, %shl543
  %add545 = add i32 %shl544, %temp2309.0900
  br label %for.inc606

if.else546:                                       ; preds = %if.else540
  %cmp547 = fcmp olt double %add384, %45
  br i1 %cmp547, label %if.then548, label %if.else552

if.then548:                                       ; preds = %if.else546
  %shl549 = shl nuw nsw i32 %j358.0901, 3
  %shl550 = shl nuw nsw i32 16, %shl549
  %add551 = add i32 %shl550, %temp2309.0900
  br label %for.inc606

if.else552:                                       ; preds = %if.else546
  %cmp553 = fcmp olt double %add384, %46
  br i1 %cmp553, label %if.then554, label %if.else558

if.then554:                                       ; preds = %if.else552
  %shl555 = shl nuw nsw i32 %j358.0901, 3
  %shl556 = shl nuw nsw i32 12, %shl555
  %add557 = add i32 %shl556, %temp2309.0900
  br label %for.inc606

if.else558:                                       ; preds = %if.else552
  %cmp559 = fcmp olt double %add384, %47
  br i1 %cmp559, label %if.then560, label %if.else564

if.then560:                                       ; preds = %if.else558
  %shl561 = shl nuw nsw i32 %j358.0901, 3
  %shl562 = shl nuw nsw i32 8, %shl561
  %add563 = add i32 %shl562, %temp2309.0900
  br label %for.inc606

if.else564:                                       ; preds = %if.else558
  %cmp565 = fcmp olt double %add384, %48
  br i1 %cmp565, label %if.then566, label %for.inc606

if.then566:                                       ; preds = %if.else564
  %shl567 = shl nuw nsw i32 %j358.0901, 3
  %shl568 = shl nuw nsw i32 4, %shl567
  %add569 = add i32 %shl568, %temp2309.0900
  br label %for.inc606

for.inc606:                                       ; preds = %if.then566, %if.else564, %if.then560, %if.then554, %if.then548, %if.then542, %if.then536, %if.then530, %if.then524, %if.then518, %if.then512, %if.then506, %if.then500, %if.then494, %if.then488, %if.then482, %if.then476, %if.then470, %if.then464, %if.then458, %if.then452, %if.then446, %if.then440, %if.then434, %if.then428, %if.then422, %if.then416, %if.then410, %if.then404, %if.then398, %if.then392, %if.then386, %if.then366
  %temp2309.1 = phi i32 [ %add369, %if.then366 ], [ %add389, %if.then386 ], [ %add395, %if.then392 ], [ %add401, %if.then398 ], [ %add407, %if.then404 ], [ %add413, %if.then410 ], [ %add419, %if.then416 ], [ %add425, %if.then422 ], [ %add431, %if.then428 ], [ %add437, %if.then434 ], [ %add443, %if.then440 ], [ %add449, %if.then446 ], [ %add455, %if.then452 ], [ %add461, %if.then458 ], [ %add467, %if.then464 ], [ %add473, %if.then470 ], [ %add479, %if.then476 ], [ %add485, %if.then482 ], [ %add491, %if.then488 ], [ %add497, %if.then494 ], [ %add503, %if.then500 ], [ %add509, %if.then506 ], [ %add515, %if.then512 ], [ %add521, %if.then518 ], [ %add527, %if.then524 ], [ %add533, %if.then530 ], [ %add539, %if.then536 ], [ %add545, %if.then542 ], [ %add551, %if.then548 ], [ %add557, %if.then554 ], [ %add563, %if.then560 ], [ %add569, %if.then566 ], [ %temp2309.0900, %if.else564 ]
  %inc607 = add nuw nsw i32 %j358.0901, 1
  %exitcond906.not = icmp eq i32 %inc607, 4
  br i1 %exitcond906.not, label %for.cond.cleanup361, label %for.body362, !llvm.loop !20

if.end617:                                        ; preds = %for.cond.cleanup361, %for.cond.cleanup64, %for.body
  ret void
}

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @ACFKernel(%struct.cartesian.coerce.0 %g_idata1.coerce, %struct.cartesian.coerce.1 %g_idata2.coerce, i32 addrspace(1)* nocapture %g_odata.coerce) local_unnamed_addr #0 {
entry:
  %0 = extractvalue %struct.cartesian.coerce.0 %g_idata1.coerce, 0
  %1 = extractvalue %struct.cartesian.coerce.0 %g_idata1.coerce, 1
  %2 = extractvalue %struct.cartesian.coerce.0 %g_idata1.coerce, 2
  %3 = extractvalue %struct.cartesian.coerce.1 %g_idata2.coerce, 0
  %4 = extractvalue %struct.cartesian.coerce.1 %g_idata2.coerce, 1
  %5 = extractvalue %struct.cartesian.coerce.1 %g_idata2.coerce, 2
  %6 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %shl = shl i32 %6, 7
  %7 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !3
  %add = add i32 %shl, %7
  %8 = tail call i32 @llvm.amdgcn.workgroup.id.y() #3
  %shl6 = shl i32 %8, 7
  %idxprom = sext i32 %add to i64
  %arrayidx = getelementptr inbounds double, double addrspace(1)* %3, i64 %idxprom
  %9 = load double, double addrspace(1)* %arrayidx, align 8, !tbaa !10
  %arrayidx9 = getelementptr inbounds double, double addrspace(1)* %4, i64 %idxprom
  %10 = load double, double addrspace(1)* %arrayidx9, align 8, !tbaa !10
  %arrayidx12 = getelementptr inbounds double, double addrspace(1)* %5, i64 %idxprom
  %11 = load double, double addrspace(1)* %arrayidx12, align 8, !tbaa !10
  %add16 = add i32 %shl6, %7
  %idxprom17 = zext i32 %add16 to i64
  %arrayidx18 = getelementptr inbounds double, double addrspace(1)* %0, i64 %idxprom17
  %12 = bitcast double addrspace(1)* %arrayidx18 to i64 addrspace(1)*
  %13 = load i64, i64 addrspace(1)* %12, align 8, !tbaa !10
  %arrayidx21405 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %7
  %14 = bitcast %struct.double3 addrspace(3)* %arrayidx21405 to i64 addrspace(3)*
  store i64 %13, i64 addrspace(3)* %14, align 8, !tbaa !12
  %arrayidx27 = getelementptr inbounds double, double addrspace(1)* %1, i64 %idxprom17
  %15 = bitcast double addrspace(1)* %arrayidx27 to i64 addrspace(1)*
  %16 = load i64, i64 addrspace(1)* %15, align 8, !tbaa !10
  %y31 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %7, i32 1
  %17 = bitcast double addrspace(3)* %y31 to i64 addrspace(3)*
  store i64 %16, i64 addrspace(3)* %17, align 8, !tbaa !14
  %arrayidx36 = getelementptr inbounds double, double addrspace(1)* %2, i64 %idxprom17
  %18 = bitcast double addrspace(1)* %arrayidx36 to i64 addrspace(1)*
  %19 = load i64, i64 addrspace(1)* %18, align 8, !tbaa !10
  %z40 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %7, i32 2
  %20 = bitcast double addrspace(3)* %z40 to i64 addrspace(3)*
  store i64 %19, i64 addrspace(3)* %20, align 8, !tbaa !15
  fence release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence acquire
  %shl41 = shl i32 %8, 19
  %add42 = add nsw i32 %add, %shl41
  %21 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 30), align 16, !tbaa !10
  %22 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 29), align 8
  %23 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 28), align 16
  %24 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 27), align 8
  %25 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 26), align 16
  %26 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 25), align 8
  %27 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 24), align 16
  %28 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 23), align 8
  %29 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 22), align 16
  %30 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 21), align 8
  %31 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 20), align 16
  %32 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 19), align 8
  %33 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 18), align 16
  %34 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 17), align 8
  %35 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 16), align 16
  %36 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 15), align 8
  %37 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 14), align 16
  %38 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 13), align 8
  %39 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 12), align 16
  %40 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 11), align 8
  %41 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 10), align 16
  %42 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 9), align 8
  %43 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 8), align 16
  %44 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 7), align 8
  %45 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 6), align 16
  %46 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 5), align 8
  %47 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 4), align 16
  %48 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 3), align 8
  %49 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 2), align 16
  %50 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 1), align 8
  %51 = load double, double addrspace(4)* getelementptr inbounds ([63 x double], [63 x double] addrspace(4)* @binbounds, i64 0, i64 0), align 16
  %52 = insertelement <2 x double> undef, double %10, i32 0
  %53 = insertelement <2 x double> %52, double %11, i32 1
  br label %for.cond43.preheader

for.cond43.preheader:                             ; preds = %for.cond.cleanup45, %entry
  %i.0413 = phi i32 [ 0, %entry ], [ %add282, %for.cond.cleanup45 ]
  br label %for.body46

for.cond.cleanup:                                 ; preds = %for.cond.cleanup45
  ret void

for.cond.cleanup45:                               ; preds = %for.inc
  %shl277 = shl i32 %i.0413, 12
  %add278 = add nsw i32 %add42, %shl277
  %idxprom279 = sext i32 %add278 to i64
  %arrayidx280408 = getelementptr inbounds i32, i32 addrspace(1)* %g_odata.coerce, i64 %idxprom279
  store i32 %temp2.1, i32 addrspace(1)* %arrayidx280408, align 4, !tbaa !4
  %add282 = add nuw nsw i32 %i.0413, 4
  %cmp = icmp ult i32 %i.0413, 124
  br i1 %cmp, label %for.cond43.preheader, label %for.cond.cleanup, !llvm.loop !21

for.body46:                                       ; preds = %for.inc, %for.cond43.preheader
  %j.0411 = phi i32 [ 0, %for.cond43.preheader ], [ %inc, %for.inc ]
  %temp2.0410 = phi i32 [ 0, %for.cond43.preheader ], [ %temp2.1, %for.inc ]
  %add47 = add nuw nsw i32 %j.0411, %i.0413
  %vec2.sroa.0.0..sroa_idx = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %add47, i32 0
  %vec2.sroa.0.0.copyload = load double, double addrspace(3)* %vec2.sroa.0.0..sroa_idx, align 8, !tbaa.struct !17
  %vec2.sroa.4.0..sroa_idx334 = getelementptr inbounds [0 x %struct.double3], [0 x %struct.double3] addrspace(3)* @sdata, i32 0, i32 %add47, i32 1
  %54 = bitcast double addrspace(3)* %vec2.sroa.4.0..sroa_idx334 to <2 x double> addrspace(3)*
  %55 = load <2 x double>, <2 x double> addrspace(3)* %54, align 8
  %mul = fmul double %9, %vec2.sroa.0.0.copyload
  %56 = fmul <2 x double> %53, %55
  %57 = extractelement <2 x double> %56, i32 0
  %add55 = fadd double %mul, %57
  %58 = extractelement <2 x double> %56, i32 1
  %add59 = fadd double %58, %add55
  %cmp60 = fcmp olt double %add59, %21
  br i1 %cmp60, label %if.then, label %if.else

if.then:                                          ; preds = %for.body46
  %shl61 = shl nuw nsw i32 %j.0411, 3
  %shl62 = shl nuw nsw i32 124, %shl61
  %add63 = add i32 %shl62, %temp2.0410
  br label %for.inc

if.else:                                          ; preds = %for.body46
  %cmp64 = fcmp olt double %add59, %22
  br i1 %cmp64, label %if.then65, label %if.else69

if.then65:                                        ; preds = %if.else
  %shl66 = shl nuw nsw i32 %j.0411, 3
  %shl67 = shl nuw nsw i32 120, %shl66
  %add68 = add i32 %shl67, %temp2.0410
  br label %for.inc

if.else69:                                        ; preds = %if.else
  %cmp70 = fcmp olt double %add59, %23
  br i1 %cmp70, label %if.then71, label %if.else75

if.then71:                                        ; preds = %if.else69
  %shl72 = shl nuw nsw i32 %j.0411, 3
  %shl73 = shl nuw nsw i32 116, %shl72
  %add74 = add i32 %shl73, %temp2.0410
  br label %for.inc

if.else75:                                        ; preds = %if.else69
  %cmp76 = fcmp olt double %add59, %24
  br i1 %cmp76, label %if.then77, label %if.else81

if.then77:                                        ; preds = %if.else75
  %shl78 = shl nuw nsw i32 %j.0411, 3
  %shl79 = shl nuw nsw i32 112, %shl78
  %add80 = add i32 %shl79, %temp2.0410
  br label %for.inc

if.else81:                                        ; preds = %if.else75
  %cmp82 = fcmp olt double %add59, %25
  br i1 %cmp82, label %if.then83, label %if.else87

if.then83:                                        ; preds = %if.else81
  %shl84 = shl nuw nsw i32 %j.0411, 3
  %shl85 = shl nuw nsw i32 108, %shl84
  %add86 = add i32 %shl85, %temp2.0410
  br label %for.inc

if.else87:                                        ; preds = %if.else81
  %cmp88 = fcmp olt double %add59, %26
  br i1 %cmp88, label %if.then89, label %if.else93

if.then89:                                        ; preds = %if.else87
  %shl90 = shl nuw nsw i32 %j.0411, 3
  %shl91 = shl nuw nsw i32 104, %shl90
  %add92 = add i32 %shl91, %temp2.0410
  br label %for.inc

if.else93:                                        ; preds = %if.else87
  %cmp94 = fcmp olt double %add59, %27
  br i1 %cmp94, label %if.then95, label %if.else99

if.then95:                                        ; preds = %if.else93
  %shl96 = shl nuw nsw i32 %j.0411, 3
  %shl97 = shl nuw nsw i32 100, %shl96
  %add98 = add i32 %shl97, %temp2.0410
  br label %for.inc

if.else99:                                        ; preds = %if.else93
  %cmp100 = fcmp olt double %add59, %28
  br i1 %cmp100, label %if.then101, label %if.else105

if.then101:                                       ; preds = %if.else99
  %shl102 = shl nuw nsw i32 %j.0411, 3
  %shl103 = shl nuw nsw i32 96, %shl102
  %add104 = add i32 %shl103, %temp2.0410
  br label %for.inc

if.else105:                                       ; preds = %if.else99
  %cmp106 = fcmp olt double %add59, %29
  br i1 %cmp106, label %if.then107, label %if.else111

if.then107:                                       ; preds = %if.else105
  %shl108 = shl nuw nsw i32 %j.0411, 3
  %shl109 = shl nuw nsw i32 92, %shl108
  %add110 = add i32 %shl109, %temp2.0410
  br label %for.inc

if.else111:                                       ; preds = %if.else105
  %cmp112 = fcmp olt double %add59, %30
  br i1 %cmp112, label %if.then113, label %if.else117

if.then113:                                       ; preds = %if.else111
  %shl114 = shl nuw nsw i32 %j.0411, 3
  %shl115 = shl nuw nsw i32 88, %shl114
  %add116 = add i32 %shl115, %temp2.0410
  br label %for.inc

if.else117:                                       ; preds = %if.else111
  %cmp118 = fcmp olt double %add59, %31
  br i1 %cmp118, label %if.then119, label %if.else123

if.then119:                                       ; preds = %if.else117
  %shl120 = shl nuw nsw i32 %j.0411, 3
  %shl121 = shl nuw nsw i32 84, %shl120
  %add122 = add i32 %shl121, %temp2.0410
  br label %for.inc

if.else123:                                       ; preds = %if.else117
  %cmp124 = fcmp olt double %add59, %32
  br i1 %cmp124, label %if.then125, label %if.else129

if.then125:                                       ; preds = %if.else123
  %shl126 = shl nuw nsw i32 %j.0411, 3
  %shl127 = shl nuw nsw i32 80, %shl126
  %add128 = add i32 %shl127, %temp2.0410
  br label %for.inc

if.else129:                                       ; preds = %if.else123
  %cmp130 = fcmp olt double %add59, %33
  br i1 %cmp130, label %if.then131, label %if.else135

if.then131:                                       ; preds = %if.else129
  %shl132 = shl nuw nsw i32 %j.0411, 3
  %shl133 = shl nuw nsw i32 76, %shl132
  %add134 = add i32 %shl133, %temp2.0410
  br label %for.inc

if.else135:                                       ; preds = %if.else129
  %cmp136 = fcmp olt double %add59, %34
  br i1 %cmp136, label %if.then137, label %if.else141

if.then137:                                       ; preds = %if.else135
  %shl138 = shl nuw nsw i32 %j.0411, 3
  %shl139 = shl nuw nsw i32 72, %shl138
  %add140 = add i32 %shl139, %temp2.0410
  br label %for.inc

if.else141:                                       ; preds = %if.else135
  %cmp142 = fcmp olt double %add59, %35
  br i1 %cmp142, label %if.then143, label %if.else147

if.then143:                                       ; preds = %if.else141
  %shl144 = shl nuw nsw i32 %j.0411, 3
  %shl145 = shl nuw nsw i32 68, %shl144
  %add146 = add i32 %shl145, %temp2.0410
  br label %for.inc

if.else147:                                       ; preds = %if.else141
  %cmp148 = fcmp olt double %add59, %36
  br i1 %cmp148, label %if.then149, label %if.else153

if.then149:                                       ; preds = %if.else147
  %shl150 = shl nuw nsw i32 %j.0411, 3
  %shl151 = shl nuw nsw i32 64, %shl150
  %add152 = add i32 %shl151, %temp2.0410
  br label %for.inc

if.else153:                                       ; preds = %if.else147
  %cmp154 = fcmp olt double %add59, %37
  br i1 %cmp154, label %if.then155, label %if.else159

if.then155:                                       ; preds = %if.else153
  %shl156 = shl nuw nsw i32 %j.0411, 3
  %shl157 = shl nuw nsw i32 60, %shl156
  %add158 = add i32 %shl157, %temp2.0410
  br label %for.inc

if.else159:                                       ; preds = %if.else153
  %cmp160 = fcmp olt double %add59, %38
  br i1 %cmp160, label %if.then161, label %if.else165

if.then161:                                       ; preds = %if.else159
  %shl162 = shl nuw nsw i32 %j.0411, 3
  %shl163 = shl nuw nsw i32 56, %shl162
  %add164 = add i32 %shl163, %temp2.0410
  br label %for.inc

if.else165:                                       ; preds = %if.else159
  %cmp166 = fcmp olt double %add59, %39
  br i1 %cmp166, label %if.then167, label %if.else171

if.then167:                                       ; preds = %if.else165
  %shl168 = shl nuw nsw i32 %j.0411, 3
  %shl169 = shl nuw nsw i32 52, %shl168
  %add170 = add i32 %shl169, %temp2.0410
  br label %for.inc

if.else171:                                       ; preds = %if.else165
  %cmp172 = fcmp olt double %add59, %40
  br i1 %cmp172, label %if.then173, label %if.else177

if.then173:                                       ; preds = %if.else171
  %shl174 = shl nuw nsw i32 %j.0411, 3
  %shl175 = shl nuw nsw i32 48, %shl174
  %add176 = add i32 %shl175, %temp2.0410
  br label %for.inc

if.else177:                                       ; preds = %if.else171
  %cmp178 = fcmp olt double %add59, %41
  br i1 %cmp178, label %if.then179, label %if.else183

if.then179:                                       ; preds = %if.else177
  %shl180 = shl nuw nsw i32 %j.0411, 3
  %shl181 = shl nuw nsw i32 44, %shl180
  %add182 = add i32 %shl181, %temp2.0410
  br label %for.inc

if.else183:                                       ; preds = %if.else177
  %cmp184 = fcmp olt double %add59, %42
  br i1 %cmp184, label %if.then185, label %if.else189

if.then185:                                       ; preds = %if.else183
  %shl186 = shl nuw nsw i32 %j.0411, 3
  %shl187 = shl nuw nsw i32 40, %shl186
  %add188 = add i32 %shl187, %temp2.0410
  br label %for.inc

if.else189:                                       ; preds = %if.else183
  %cmp190 = fcmp olt double %add59, %43
  br i1 %cmp190, label %if.then191, label %if.else195

if.then191:                                       ; preds = %if.else189
  %shl192 = shl nuw nsw i32 %j.0411, 3
  %shl193 = shl nuw nsw i32 36, %shl192
  %add194 = add i32 %shl193, %temp2.0410
  br label %for.inc

if.else195:                                       ; preds = %if.else189
  %cmp196 = fcmp olt double %add59, %44
  br i1 %cmp196, label %if.then197, label %if.else201

if.then197:                                       ; preds = %if.else195
  %shl198 = shl nuw nsw i32 %j.0411, 3
  %shl199 = shl nuw nsw i32 32, %shl198
  %add200 = add i32 %shl199, %temp2.0410
  br label %for.inc

if.else201:                                       ; preds = %if.else195
  %cmp202 = fcmp olt double %add59, %45
  br i1 %cmp202, label %if.then203, label %if.else207

if.then203:                                       ; preds = %if.else201
  %shl204 = shl nuw nsw i32 %j.0411, 3
  %shl205 = shl nuw nsw i32 28, %shl204
  %add206 = add i32 %shl205, %temp2.0410
  br label %for.inc

if.else207:                                       ; preds = %if.else201
  %cmp208 = fcmp olt double %add59, %46
  br i1 %cmp208, label %if.then209, label %if.else213

if.then209:                                       ; preds = %if.else207
  %shl210 = shl nuw nsw i32 %j.0411, 3
  %shl211 = shl nuw nsw i32 24, %shl210
  %add212 = add i32 %shl211, %temp2.0410
  br label %for.inc

if.else213:                                       ; preds = %if.else207
  %cmp214 = fcmp olt double %add59, %47
  br i1 %cmp214, label %if.then215, label %if.else219

if.then215:                                       ; preds = %if.else213
  %shl216 = shl nuw nsw i32 %j.0411, 3
  %shl217 = shl nuw nsw i32 20, %shl216
  %add218 = add i32 %shl217, %temp2.0410
  br label %for.inc

if.else219:                                       ; preds = %if.else213
  %cmp220 = fcmp olt double %add59, %48
  br i1 %cmp220, label %if.then221, label %if.else225

if.then221:                                       ; preds = %if.else219
  %shl222 = shl nuw nsw i32 %j.0411, 3
  %shl223 = shl nuw nsw i32 16, %shl222
  %add224 = add i32 %shl223, %temp2.0410
  br label %for.inc

if.else225:                                       ; preds = %if.else219
  %cmp226 = fcmp olt double %add59, %49
  br i1 %cmp226, label %if.then227, label %if.else231

if.then227:                                       ; preds = %if.else225
  %shl228 = shl nuw nsw i32 %j.0411, 3
  %shl229 = shl nuw nsw i32 12, %shl228
  %add230 = add i32 %shl229, %temp2.0410
  br label %for.inc

if.else231:                                       ; preds = %if.else225
  %cmp232 = fcmp olt double %add59, %50
  br i1 %cmp232, label %if.then233, label %if.else237

if.then233:                                       ; preds = %if.else231
  %shl234 = shl nuw nsw i32 %j.0411, 3
  %shl235 = shl nuw nsw i32 8, %shl234
  %add236 = add i32 %shl235, %temp2.0410
  br label %for.inc

if.else237:                                       ; preds = %if.else231
  %cmp238 = fcmp olt double %add59, %51
  br i1 %cmp238, label %if.then239, label %for.inc

if.then239:                                       ; preds = %if.else237
  %shl240 = shl nuw nsw i32 %j.0411, 3
  %shl241 = shl nuw nsw i32 4, %shl240
  %add242 = add i32 %shl241, %temp2.0410
  br label %for.inc

for.inc:                                          ; preds = %if.then239, %if.else237, %if.then233, %if.then227, %if.then221, %if.then215, %if.then209, %if.then203, %if.then197, %if.then191, %if.then185, %if.then179, %if.then173, %if.then167, %if.then161, %if.then155, %if.then149, %if.then143, %if.then137, %if.then131, %if.then125, %if.then119, %if.then113, %if.then107, %if.then101, %if.then95, %if.then89, %if.then83, %if.then77, %if.then71, %if.then65, %if.then
  %temp2.1 = phi i32 [ %add63, %if.then ], [ %add68, %if.then65 ], [ %add74, %if.then71 ], [ %add80, %if.then77 ], [ %add86, %if.then83 ], [ %add92, %if.then89 ], [ %add98, %if.then95 ], [ %add104, %if.then101 ], [ %add110, %if.then107 ], [ %add116, %if.then113 ], [ %add122, %if.then119 ], [ %add128, %if.then125 ], [ %add134, %if.then131 ], [ %add140, %if.then137 ], [ %add146, %if.then143 ], [ %add152, %if.then149 ], [ %add158, %if.then155 ], [ %add164, %if.then161 ], [ %add170, %if.then167 ], [ %add176, %if.then173 ], [ %add182, %if.then179 ], [ %add188, %if.then185 ], [ %add194, %if.then191 ], [ %add200, %if.then197 ], [ %add206, %if.then203 ], [ %add212, %if.then209 ], [ %add218, %if.then215 ], [ %add224, %if.then221 ], [ %add230, %if.then227 ], [ %add236, %if.then233 ], [ %add242, %if.then239 ], [ %temp2.0410, %if.else237 ]
  %inc = add nuw nsw i32 %j.0411, 1
  %exitcond.not = icmp eq i32 %inc, 4
  br i1 %exitcond.not, label %for.cond.cleanup45, label %for.body46, !llvm.loop !22
}

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.x() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.x() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.y() #1

; Function Attrs: convergent nounwind willreturn
declare void @llvm.amdgcn.s.barrier() #2

attributes #0 = { convergent norecurse nounwind "amdgpu-flat-work-group-size"="1,256" "amdgpu-implicitarg-num-bytes"="56" "correctly-rounded-divide-sqrt-fp-math"="false" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "uniform-work-group-size"="true" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #1 = { nounwind readnone speculatable willreturn }
attributes #2 = { convergent nounwind willreturn }
attributes #3 = { nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"PIC Level", i32 1}
!2 = !{!"clang version 12.0.0 (/data/home/chh/darm-amdgpu-dag-b2b-eval/darm-code/clang 494879a5ba07d139550b6c2e61b0c9962c475d68)"}
!3 = !{i32 0, i32 1024}
!4 = !{!5, !5, i64 0}
!5 = !{!"int", !6, i64 0}
!6 = !{!"omnipotent char", !7, i64 0}
!7 = !{!"Simple C++ TBAA"}
!8 = distinct !{!8, !9}
!9 = !{!"llvm.loop.unroll.disable"}
!10 = !{!11, !11, i64 0}
!11 = !{!"double", !6, i64 0}
!12 = !{!13, !11, i64 0}
!13 = !{!"_ZTS7double3", !11, i64 0, !11, i64 8, !11, i64 16}
!14 = !{!13, !11, i64 8}
!15 = !{!13, !11, i64 16}
!16 = distinct !{!16, !9}
!17 = !{i64 0, i64 8, !10, i64 8, i64 8, !10, i64 16, i64 8, !10}
!18 = distinct !{!18, !9}
!19 = distinct !{!19, !9}
!20 = distinct !{!20, !9}
!21 = distinct !{!21, !9}
!22 = distinct !{!22, !9}
