; ModuleID = '/home/chh/cgo22ae-darm-v7/benchmarks_oss/kernels/cholla_exact.hip'
source_filename = "/home/chh/cgo22ae-darm-v7/benchmarks_oss/kernels/cholla_exact.hip"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @cholla_exact_kernel(double addrspace(1)* noalias nocapture readonly %inL.coerce, double addrspace(1)* noalias nocapture readonly %inR.coerce, double addrspace(1)* noalias nocapture %outFlux.coerce, i32 %n, double %gamma) local_unnamed_addr #0 {
entry:
  %0 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %1 = tail call i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr() #3
  %arrayidx.i.i = getelementptr inbounds i8, i8 addrspace(4)* %1, i64 12
  %2 = bitcast i8 addrspace(4)* %arrayidx.i.i to i16 addrspace(4)*
  %3 = load i16, i16 addrspace(4)* %2, align 4, !tbaa !3
  %conv.i.i = zext i16 %3 to i32
  %mul = mul i32 %0, %conv.i.i
  %4 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !7
  %add = add i32 %mul, %4
  %cmp.not = icmp slt i32 %add, %n
  br i1 %cmp.not, label %if.end, label %cleanup

if.end:                                           ; preds = %entry
  %idxprom = sext i32 %add to i64
  %arrayidx538 = getelementptr inbounds double, double addrspace(1)* %inL.coerce, i64 %idxprom
  %5 = load double, double addrspace(1)* %arrayidx538, align 8, !tbaa !8
  %6 = tail call contract double @llvm.maxnum.f64(double %5, double 0x3D719799812DEA11) #3
  %add10 = add nsw i32 %add, %n
  %idxprom11 = sext i32 %add10 to i64
  %arrayidx12539 = getelementptr inbounds double, double addrspace(1)* %inL.coerce, i64 %idxprom11
  %7 = load double, double addrspace(1)* %arrayidx12539, align 8, !tbaa !8
  %mul13 = shl nsw i32 %n, 1
  %add14 = add nsw i32 %add, %mul13
  %idxprom15 = sext i32 %add14 to i64
  %arrayidx16540 = getelementptr inbounds double, double addrspace(1)* %inL.coerce, i64 %idxprom15
  %8 = load double, double addrspace(1)* %arrayidx16540, align 8, !tbaa !8
  %mul17 = mul nsw i32 %n, 3
  %add18 = add nsw i32 %add, %mul17
  %idxprom19 = sext i32 %add18 to i64
  %arrayidx20541 = getelementptr inbounds double, double addrspace(1)* %inL.coerce, i64 %idxprom19
  %9 = load double, double addrspace(1)* %arrayidx20541, align 8, !tbaa !8
  %mul21 = shl nsw i32 %n, 2
  %add22 = add nsw i32 %add, %mul21
  %idxprom23 = sext i32 %add22 to i64
  %arrayidx24542 = getelementptr inbounds double, double addrspace(1)* %inL.coerce, i64 %idxprom23
  %10 = load double, double addrspace(1)* %arrayidx24542, align 8, !tbaa !8
  %11 = tail call contract double @llvm.maxnum.f64(double %10, double 0x3D719799812DEA11) #3
  %arrayidx29543 = getelementptr inbounds double, double addrspace(1)* %inR.coerce, i64 %idxprom
  %12 = load double, double addrspace(1)* %arrayidx29543, align 8, !tbaa !8
  %13 = tail call contract double @llvm.maxnum.f64(double %12, double 0x3D719799812DEA11) #3
  %arrayidx34544 = getelementptr inbounds double, double addrspace(1)* %inR.coerce, i64 %idxprom11
  %14 = load double, double addrspace(1)* %arrayidx34544, align 8, !tbaa !8
  %arrayidx38545 = getelementptr inbounds double, double addrspace(1)* %inR.coerce, i64 %idxprom15
  %15 = load double, double addrspace(1)* %arrayidx38545, align 8, !tbaa !8
  %arrayidx42546 = getelementptr inbounds double, double addrspace(1)* %inR.coerce, i64 %idxprom19
  %16 = load double, double addrspace(1)* %arrayidx42546, align 8, !tbaa !8
  %arrayidx46547 = getelementptr inbounds double, double addrspace(1)* %inR.coerce, i64 %idxprom23
  %17 = load double, double addrspace(1)* %arrayidx46547, align 8, !tbaa !8
  %18 = tail call contract double @llvm.maxnum.f64(double %17, double 0x3D719799812DEA11) #3
  %mul48 = fmul contract double %11, %gamma
  %div = fdiv contract double %mul48, %6
  %call.i559 = tail call contract double @__ocml_sqrt_f64(double %div) #4
  %mul50 = fmul contract double %18, %gamma
  %div51 = fdiv contract double %mul50, %13
  %call.i560 = tail call contract double @__ocml_sqrt_f64(double %div51) #4
  %sub = fadd contract double %gamma, -1.000000e+00
  %mul53 = fmul contract double %gamma, 2.000000e+00
  %div54 = fdiv contract double %sub, %mul53
  %add55 = fadd contract double %gamma, 1.000000e+00
  %div57 = fdiv contract double %add55, %mul53
  %div59 = fdiv contract double 2.000000e+00, %sub
  %div61 = fdiv contract double 2.000000e+00, %add55
  %div64 = fdiv contract double %sub, %add55
  %mul66 = fmul contract double %sub, 5.000000e-01
  %div3.i = fdiv contract double %mul53, %sub
  %19 = tail call contract double @llvm.minnum.f64(double %11, double %18) #3
  %20 = tail call contract double @llvm.maxnum.f64(double %11, double %18) #3
  %div9.i = fdiv contract double %20, %19
  %add10.i = fadd contract double %11, %18
  %mul11.i = fmul contract double %add10.i, 5.000000e-01
  %sub12.i = fsub contract double %14, %7
  %mul13.i = fmul contract double %sub12.i, 1.250000e-01
  %add14.i = fadd contract double %6, %13
  %mul15.i = fmul contract double %add14.i, %mul13.i
  %add16.i = fadd contract double %call.i559, %call.i560
  %mul17.i = fmul contract double %mul15.i, %add16.i
  %sub18.i = fsub contract double %mul11.i, %mul17.i
  %21 = tail call contract double @llvm.maxnum.f64(double %sub18.i, double 0x3EB0C6F7A0B5ED8D) #3
  %cmp.i = fcmp contract ugt double %div9.i, 2.000000e+00
  %cmp20.i = fcmp contract ugt double %19, %21
  %or.cond.i = or i1 %cmp.i, %cmp20.i
  %cmp22.i = fcmp contract ugt double %21, %20
  %or.cond145.i = or i1 %cmp22.i, %or.cond.i
  br i1 %or.cond145.i, label %if.else.i, label %_Z13guessP_cholladddddddddRd.exit

if.else.i:                                        ; preds = %if.end
  %cmp23.i = fcmp contract olt double %21, %19
  br i1 %cmp23.i, label %if.then24.i, label %if.else58.i

if.then24.i:                                      ; preds = %if.else.i
  %div25.i = fdiv contract double %11, %18
  %call.i148.i = tail call contract double @__ocml_pow_f64(double %div25.i, double %div54) #4
  %mul27.i = fmul contract double %7, %call.i148.i
  %div28.i = fdiv contract double %mul27.i, %call.i559
  %div29.i = fdiv contract double %14, %call.i560
  %add30.i = fadd contract double %div29.i, %div28.i
  %sub33.i = fadd contract double %call.i148.i, -1.000000e+00
  %mul34.i = fmul contract double %div59, %sub33.i
  %add35.i = fadd contract double %mul34.i, %add30.i
  %div36.i = fdiv contract double %call.i148.i, %call.i559
  %div37.i = fdiv contract double 1.000000e+00, %call.i560
  %add38.i = fadd contract double %div37.i, %div36.i
  %div39.i = fdiv contract double %add35.i, %add38.i
  %sub42.i = fsub contract double %7, %div39.i
  %mul43.i = fmul contract double %mul66, %sub42.i
  %div44.i = fdiv contract double %mul43.i, %call.i559
  %add45.i = fadd contract double %div44.i, 1.000000e+00
  %sub48.i = fsub contract double %div39.i, %14
  %mul49.i = fmul contract double %mul66, %sub48.i
  %div50.i = fdiv contract double %mul49.i, %call.i560
  %add51.i = fadd contract double %div50.i, 1.000000e+00
  %call.i149.i = tail call contract double @__ocml_pow_f64(double %add45.i, double %div3.i) #4
  %mul53.i = fmul contract double %11, %call.i149.i
  %call.i147.i = tail call contract double @__ocml_pow_f64(double %add51.i, double %div3.i) #4
  %mul55.i = fmul contract double %18, %call.i147.i
  %add56.i = fadd contract double %mul53.i, %mul55.i
  %mul57.i = fmul contract double %add56.i, 5.000000e-01
  br label %_Z13guessP_cholladddddddddRd.exit

if.else58.i:                                      ; preds = %if.else.i
  %div59.i = fdiv contract double %div61, %6
  %mul60.i = fmul contract double %div64, %11
  %add61.i = fadd contract double %mul60.i, %21
  %div62.i = fdiv contract double %div59.i, %add61.i
  %call.i146.i = tail call contract double @__ocml_sqrt_f64(double %div62.i) #4
  %div64.i = fdiv contract double %div61, %13
  %mul65.i = fmul contract double %div64, %18
  %add66.i = fadd contract double %mul65.i, %21
  %div67.i = fdiv contract double %div64.i, %add66.i
  %call.i.i = tail call contract double @__ocml_sqrt_f64(double %div67.i) #4
  %mul69.i = fmul contract double %11, %call.i146.i
  %mul70.i = fmul contract double %18, %call.i.i
  %add71.i = fadd contract double %mul69.i, %mul70.i
  %sub73.i = fsub contract double %add71.i, %sub12.i
  %add74.i = fadd contract double %call.i146.i, %call.i.i
  %div75.i = fdiv contract double %sub73.i, %add74.i
  %22 = tail call contract double @llvm.maxnum.f64(double %div75.i, double 0x3EB0C6F7A0B5ED8D) #3
  br label %_Z13guessP_cholladddddddddRd.exit

_Z13guessP_cholladddddddddRd.exit:                ; preds = %if.end, %if.then24.i, %if.else58.i
  %pM.0 = phi double [ %mul57.i, %if.then24.i ], [ %22, %if.else58.i ], [ %21, %if.end ]
  %mul71 = fmul contract double %div59, %call.i559
  %mul75 = fmul contract double %6, %call.i559
  %div76 = fdiv contract double 1.000000e+00, %mul75
  %fneg = fneg contract double %div57
  %div79 = fdiv contract double %div61, %6
  %mul80 = fmul contract double %div64, %11
  %mul97 = fmul contract double %div59, %call.i560
  %mul101 = fmul contract double %13, %call.i560
  %div102 = fdiv contract double 1.000000e+00, %mul101
  %div108 = fdiv contract double %div61, %13
  %mul110 = fmul contract double %div64, %18
  br label %for.body

for.cond.cleanup:                                 ; preds = %if.end123
  %add131 = fadd contract double %7, %14
  %add132 = fadd contract double %add131, %fR.1
  %sub133 = fsub contract double %add132, %fL.1
  %mul134 = fmul contract double %sub133, 5.000000e-01
  %cmp135 = fcmp contract ult double %mul134, 0.000000e+00
  br i1 %cmp135, label %if.else188, label %if.then136

for.body:                                         ; preds = %_Z13guessP_cholladddddddddRd.exit, %if.end123
  %it.0584 = phi i32 [ 0, %_Z13guessP_cholladddddddddRd.exit ], [ %inc, %if.end123 ]
  %pM.1583 = phi double [ %pM.0, %_Z13guessP_cholladddddddddRd.exit ], [ %23, %if.end123 ]
  %cmp68 = fcmp contract ugt double %pM.1583, %11
  br i1 %cmp68, label %if.else, label %if.then69

if.then69:                                        ; preds = %for.body
  %div70 = fdiv contract double %pM.1583, %11
  %call.i561 = tail call contract double @__ocml_pow_f64(double %div70, double %div54) #4
  %sub73 = fadd contract double %call.i561, -1.000000e+00
  %mul74 = fmul contract double %mul71, %sub73
  %call.i562 = tail call contract double @__ocml_pow_f64(double %div70, double %fneg) #4
  %mul78 = fmul contract double %div76, %call.i562
  br label %if.end92

if.else:                                          ; preds = %for.body
  %add81 = fadd contract double %mul80, %pM.1583
  %div82 = fdiv contract double %div79, %add81
  %call.i563 = tail call contract double @__ocml_sqrt_f64(double %div82) #4
  %sub84 = fsub contract double %pM.1583, %11
  %mul85 = fmul contract double %sub84, %call.i563
  %mul87 = fmul contract double %sub84, 5.000000e-01
  %div89 = fdiv contract double %mul87, %add81
  %sub90 = fsub contract double 1.000000e+00, %div89
  %mul91 = fmul contract double %sub90, %call.i563
  br label %if.end92

if.end92:                                         ; preds = %if.else, %if.then69
  %fLd.0 = phi double [ %mul78, %if.then69 ], [ %mul91, %if.else ]
  %fL.1 = phi double [ %mul74, %if.then69 ], [ %mul85, %if.else ]
  %cmp93 = fcmp contract ugt double %pM.1583, %18
  br i1 %cmp93, label %if.else106, label %if.then94

if.then94:                                        ; preds = %if.end92
  %div96 = fdiv contract double %pM.1583, %18
  %call.i564 = tail call contract double @__ocml_pow_f64(double %div96, double %div54) #4
  %sub99 = fadd contract double %call.i564, -1.000000e+00
  %mul100 = fmul contract double %mul97, %sub99
  %call.i565 = tail call contract double @__ocml_pow_f64(double %div96, double %fneg) #4
  %mul105 = fmul contract double %div102, %call.i565
  br label %if.end123

if.else106:                                       ; preds = %if.end92
  %add112 = fadd contract double %mul110, %pM.1583
  %div113 = fdiv contract double %div108, %add112
  %call.i566 = tail call contract double @__ocml_sqrt_f64(double %div113) #4
  %sub115 = fsub contract double %pM.1583, %18
  %mul116 = fmul contract double %sub115, %call.i566
  %mul118 = fmul contract double %sub115, 5.000000e-01
  %div120 = fdiv contract double %mul118, %add112
  %sub121 = fsub contract double 1.000000e+00, %div120
  %mul122 = fmul contract double %sub121, %call.i566
  br label %if.end123

if.end123:                                        ; preds = %if.else106, %if.then94
  %fRd.0 = phi double [ %mul105, %if.then94 ], [ %mul122, %if.else106 ]
  %fR.1 = phi double [ %mul100, %if.then94 ], [ %mul116, %if.else106 ]
  %add124 = fadd contract double %fL.1, %fR.1
  %add125 = fadd contract double %14, %add124
  %sub126 = fsub contract double %add125, %7
  %add127 = fadd contract double %fLd.0, %fRd.0
  %div128 = fdiv contract double %sub126, %add127
  %sub129 = fsub contract double %pM.1583, %div128
  %23 = tail call contract double @llvm.maxnum.f64(double %sub129, double 0x3EB0C6F7A0B5ED8D) #3
  %inc = add nuw nsw i32 %it.0584, 1
  %exitcond.not = icmp eq i32 %inc, 6
  br i1 %exitcond.not, label %for.cond.cleanup, label %for.body

if.then136:                                       ; preds = %for.cond.cleanup
  %cmp137 = fcmp contract ugt double %23, %11
  br i1 %cmp137, label %if.else171, label %if.then138

if.then138:                                       ; preds = %if.then136
  %sub139 = fsub contract double %7, %call.i559
  %cmp140 = fcmp contract ult double %sub139, 0.000000e+00
  br i1 %cmp140, label %if.else142, label %if.end242

if.else142:                                       ; preds = %if.then138
  %div143 = fdiv contract double %23, %11
  %call.i567 = tail call contract double @__ocml_pow_f64(double %div143, double %div54) #4
  %mul145 = fmul contract double %call.i559, %call.i567
  %sub146 = fsub contract double %mul134, %mul145
  %cmp147 = fcmp contract olt double %sub146, 0.000000e+00
  br i1 %cmp147, label %if.then148, label %if.else153

if.then148:                                       ; preds = %if.else142
  %div150 = fdiv contract double 1.000000e+00, %gamma
  %call.i568 = tail call contract double @__ocml_pow_f64(double %div143, double %div150) #4
  br label %if.end169

if.else153:                                       ; preds = %if.else142
  %mul154 = fmul contract double %mul66, %7
  %add155 = fadd contract double %mul154, %call.i559
  %mul156 = fmul contract double %div61, %add155
  %div160 = fdiv contract double %mul156, %call.i559
  %call.i569 = tail call contract double @__ocml_pow_f64(double %div160, double %div59) #4
  %call.i558 = tail call contract double @__ocml_pow_f64(double %div160, double %div3.i) #4
  %mul168 = fmul contract double %11, %call.i558
  br label %if.end169

if.end169:                                        ; preds = %if.else153, %if.then148
  %pS.0 = phi double [ %23, %if.then148 ], [ %mul168, %if.else153 ]
  %uS.0 = phi double [ %mul134, %if.then148 ], [ %mul156, %if.else153 ]
  %call151.pn = phi double [ %call.i568, %if.then148 ], [ %call.i569, %if.else153 ]
  %dS.0 = fmul contract double %6, %call151.pn
  br label %if.end242

if.else171:                                       ; preds = %if.then136
  %div172 = fdiv contract double %23, %11
  %mul173 = fmul contract double %div57, %div172
  %add174 = fadd contract double %div54, %mul173
  %call.i557 = tail call contract double @__ocml_sqrt_f64(double %add174) #4
  %mul176 = fmul contract double %call.i559, %call.i557
  %sub177 = fsub contract double %7, %mul176
  %cmp178 = fcmp contract ult double %sub177, 0.000000e+00
  br i1 %cmp178, label %if.else180, label %if.end242

if.else180:                                       ; preds = %if.else171
  %add181 = fadd contract double %div64, %div172
  %mul182 = fmul contract double %6, %add181
  %mul183 = fmul contract double %div64, %div172
  %add184 = fadd contract double %mul183, 1.000000e+00
  %div185 = fdiv contract double %mul182, %add184
  br label %if.end242

if.else188:                                       ; preds = %for.cond.cleanup
  %cmp189 = fcmp contract ogt double %23, %18
  br i1 %cmp189, label %if.then190, label %if.else206

if.then190:                                       ; preds = %if.else188
  %div191 = fdiv contract double %23, %18
  %mul192 = fmul contract double %div57, %div191
  %add193 = fadd contract double %div54, %mul192
  %call.i556 = tail call contract double @__ocml_sqrt_f64(double %add193) #4
  %mul195 = fmul contract double %call.i560, %call.i556
  %add196 = fadd contract double %14, %mul195
  %cmp197 = fcmp contract ugt double %add196, 0.000000e+00
  br i1 %cmp197, label %if.else199, label %if.end242

if.else199:                                       ; preds = %if.then190
  %add200 = fadd contract double %div64, %div191
  %mul201 = fmul contract double %13, %add200
  %mul202 = fmul contract double %div64, %div191
  %add203 = fadd contract double %mul202, 1.000000e+00
  %div204 = fdiv contract double %mul201, %add203
  br label %if.end242

if.else206:                                       ; preds = %if.else188
  %add207 = fadd contract double %14, %call.i560
  %cmp208 = fcmp contract ugt double %add207, 0.000000e+00
  br i1 %cmp208, label %if.else210, label %if.end242

if.else210:                                       ; preds = %if.else206
  %div211 = fdiv contract double %23, %18
  %call.i555 = tail call contract double @__ocml_pow_f64(double %div211, double %div54) #4
  %mul213 = fmul contract double %call.i560, %call.i555
  %add214 = fadd contract double %mul134, %mul213
  %cmp215 = fcmp contract ult double %add214, 0.000000e+00
  br i1 %cmp215, label %if.else221, label %if.then216

if.then216:                                       ; preds = %if.else210
  %div218 = fdiv contract double 1.000000e+00, %gamma
  %call.i554 = tail call contract double @__ocml_pow_f64(double %div211, double %div218) #4
  br label %if.end239

if.else221:                                       ; preds = %if.else210
  %mul223 = fmul contract double %mul66, %14
  %add224 = fsub contract double %mul223, %call.i560
  %mul225 = fmul contract double %div61, %add224
  %sub228 = fsub contract double %call.i560, %mul223
  %mul229 = fmul contract double %div61, %sub228
  %div230 = fdiv contract double %mul229, %call.i560
  %call.i553 = tail call contract double @__ocml_pow_f64(double %div230, double %div59) #4
  %call.i = tail call contract double @__ocml_pow_f64(double %div230, double %div3.i) #4
  %mul238 = fmul contract double %18, %call.i
  br label %if.end239

if.end239:                                        ; preds = %if.else221, %if.then216
  %pS.4 = phi double [ %23, %if.then216 ], [ %mul238, %if.else221 ]
  %uS.4 = phi double [ %mul134, %if.then216 ], [ %mul225, %if.else221 ]
  %call219.pn = phi double [ %call.i554, %if.then216 ], [ %call.i553, %if.else221 ]
  %dS.4 = fmul contract double %13, %call219.pn
  br label %if.end242

if.end242:                                        ; preds = %if.end239, %if.else206, %if.else199, %if.then190, %if.else180, %if.else171, %if.end169, %if.then138
  %wS.0 = phi double [ %9, %if.then138 ], [ %9, %if.end169 ], [ %9, %if.else171 ], [ %9, %if.else180 ], [ %16, %if.then190 ], [ %16, %if.else199 ], [ %16, %if.else206 ], [ %16, %if.end239 ]
  %vS.0 = phi double [ %8, %if.then138 ], [ %8, %if.end169 ], [ %8, %if.else171 ], [ %8, %if.else180 ], [ %15, %if.then190 ], [ %15, %if.else199 ], [ %15, %if.else206 ], [ %15, %if.end239 ]
  %pS.6 = phi double [ %11, %if.then138 ], [ %pS.0, %if.end169 ], [ %11, %if.else171 ], [ %23, %if.else180 ], [ %18, %if.then190 ], [ %23, %if.else199 ], [ %18, %if.else206 ], [ %pS.4, %if.end239 ]
  %uS.6 = phi double [ %7, %if.then138 ], [ %uS.0, %if.end169 ], [ %7, %if.else171 ], [ %mul134, %if.else180 ], [ %14, %if.then190 ], [ %mul134, %if.else199 ], [ %14, %if.else206 ], [ %uS.4, %if.end239 ]
  %dS.6 = phi double [ %6, %if.then138 ], [ %dS.0, %if.end169 ], [ %6, %if.else171 ], [ %div185, %if.else180 ], [ %13, %if.then190 ], [ %div204, %if.else199 ], [ %13, %if.else206 ], [ %dS.4, %if.end239 ]
  %div244 = fdiv contract double %pS.6, %sub
  %mul245 = fmul contract double %dS.6, 5.000000e-01
  %mul246 = fmul contract double %uS.6, %uS.6
  %mul247 = fmul contract double %vS.0, %vS.0
  %add248 = fadd contract double %mul247, %mul246
  %mul249 = fmul contract double %wS.0, %wS.0
  %add250 = fadd contract double %mul249, %add248
  %mul251 = fmul contract double %mul245, %add250
  %add252 = fadd contract double %div244, %mul251
  %mul253 = fmul contract double %uS.6, %dS.6
  %arrayidx257548 = getelementptr inbounds double, double addrspace(1)* %outFlux.coerce, i64 %idxprom
  store double %mul253, double addrspace(1)* %arrayidx257548, align 8, !tbaa !8
  %mul259 = fmul contract double %uS.6, %mul253
  %add260 = fadd contract double %pS.6, %mul259
  %arrayidx264549 = getelementptr inbounds double, double addrspace(1)* %outFlux.coerce, i64 %idxprom11
  store double %add260, double addrspace(1)* %arrayidx264549, align 8, !tbaa !8
  %mul266 = fmul contract double %vS.0, %mul253
  %arrayidx270550 = getelementptr inbounds double, double addrspace(1)* %outFlux.coerce, i64 %idxprom15
  store double %mul266, double addrspace(1)* %arrayidx270550, align 8, !tbaa !8
  %mul272 = fmul contract double %wS.0, %mul253
  %arrayidx276551 = getelementptr inbounds double, double addrspace(1)* %outFlux.coerce, i64 %idxprom19
  store double %mul272, double addrspace(1)* %arrayidx276551, align 8, !tbaa !8
  %add277 = fadd contract double %pS.6, %add252
  %mul278 = fmul contract double %uS.6, %add277
  %arrayidx282552 = getelementptr inbounds double, double addrspace(1)* %outFlux.coerce, i64 %idxprom23
  store double %mul278, double addrspace(1)* %arrayidx282552, align 8, !tbaa !8
  br label %cleanup

cleanup:                                          ; preds = %entry, %if.end242
  ret void
}

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.x() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare align 4 i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.x() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare double @llvm.maxnum.f64(double, double) #1

; Function Attrs: convergent nounwind
declare hidden double @__ocml_sqrt_f64(double) local_unnamed_addr #2

; Function Attrs: nounwind readnone speculatable willreturn
declare double @llvm.minnum.f64(double, double) #1

; Function Attrs: convergent nounwind
declare hidden double @__ocml_pow_f64(double, double) local_unnamed_addr #2

attributes #0 = { convergent norecurse nounwind "amdgpu-flat-work-group-size"="1,256" "amdgpu-implicitarg-num-bytes"="56" "correctly-rounded-divide-sqrt-fp-math"="false" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "uniform-work-group-size"="true" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #1 = { nounwind readnone speculatable willreturn }
attributes #2 = { convergent nounwind "correctly-rounded-divide-sqrt-fp-math"="false" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "no-infs-fp-math"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #3 = { nounwind }
attributes #4 = { convergent nounwind }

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
