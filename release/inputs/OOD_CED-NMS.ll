; ModuleID = '/data/home/chh/darm-amdgpu-dag-b2b-eval/expanded_oos/src_ir/ced.raw.ll'
source_filename = "/data/home/chh/darm-amdgpu-dag-b2b-eval/expanded_oos/src_ir/ced.hip"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

@_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem = internal unnamed_addr addrspace(3) global [324 x i32] undef, align 16

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z19non_max_supp_kernelPKhPhS0_ii(i8 addrspace(1)* noalias nocapture readonly %data.coerce, i8 addrspace(1)* noalias nocapture %out.coerce, i8 addrspace(1)* noalias nocapture readonly %theta.coerce, i32 %rows, i32 %cols) local_unnamed_addr #0 {
entry:
  %0 = tail call i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr() #3
  %arrayidx.i.i = getelementptr inbounds i8, i8 addrspace(4)* %0, i64 12
  %1 = bitcast i8 addrspace(4)* %arrayidx.i.i to i16 addrspace(4)*
  %2 = load i16, i16 addrspace(4)* %1, align 4, !tbaa !3
  %conv.i.i = zext i16 %2 to i32
  %3 = tail call i32 @llvm.amdgcn.workitem.id.y() #3, !range !7
  %add = add nuw nsw i32 %3, 1
  %4 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !7
  %add6 = add nuw nsw i32 %4, 1
  %5 = tail call i32 @llvm.amdgcn.workgroup.id.y() #3
  %arrayidx.i.i411 = getelementptr inbounds i8, i8 addrspace(4)* %0, i64 14
  %6 = bitcast i8 addrspace(4)* %arrayidx.i.i411 to i16 addrspace(4)*
  %7 = load i16, i16 addrspace(4)* %6, align 2, !tbaa !3
  %conv.i.i412 = zext i16 %7 to i32
  %mul = mul i32 %5, %conv.i.i412
  %add9 = add i32 %mul, %add
  %8 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %mul12 = mul i32 %8, %conv.i.i
  %add13 = add i32 %mul12, %add6
  %mul14 = mul nsw i32 %add9, %cols
  %add15 = add nsw i32 %add13, %mul14
  %idxprom = sext i32 %add15 to i64
  %arrayidx374 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom
  %9 = load i8, i8 addrspace(1)* %arrayidx374, align 1, !tbaa !8
  %conv = zext i8 %9 to i32
  %add16 = add nuw nsw i32 %conv.i.i, 2
  %mul17 = mul nuw nsw i32 %add16, %add
  %add18 = add nuw nsw i32 %mul17, %add6
  %arrayidx20375 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add18
  store i32 %conv, i32 addrspace(3)* %arrayidx20375, align 4, !tbaa !9
  %cmp = icmp eq i32 %3, 0
  br i1 %cmp, label %if.then, label %if.else55

if.then:                                          ; preds = %entry
  %sub = sub nsw i32 %add15, %cols
  %idxprom21 = sext i32 %sub to i64
  %arrayidx22404 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom21
  %10 = load i8, i8 addrspace(1)* %arrayidx22404, align 1, !tbaa !8
  %conv23 = zext i8 %10 to i32
  %arrayidx28405 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add6
  store i32 %conv23, i32 addrspace(3)* %arrayidx28405, align 4, !tbaa !9
  %cmp29 = icmp eq i32 %4, 0
  br i1 %cmp29, label %if.then30, label %if.else

if.then30:                                        ; preds = %if.then
  %sub32 = add nsw i32 %sub, -1
  %idxprom33 = sext i32 %sub32 to i64
  %arrayidx34408 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom33
  %11 = load i8, i8 addrspace(1)* %arrayidx34408, align 1, !tbaa !8
  %conv35 = zext i8 %11 to i32
  store i32 %conv35, i32 addrspace(3)* getelementptr inbounds ([324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 0), align 16, !tbaa !9
  br label %if.then101

if.else:                                          ; preds = %if.then
  %cmp41 = icmp eq i32 %add6, %conv.i.i
  br i1 %cmp41, label %if.then42, label %if.else111

if.then42:                                        ; preds = %if.else
  %add44 = add nsw i32 %sub, 1
  %idxprom45 = sext i32 %add44 to i64
  %arrayidx46406 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom45
  %add50 = add nuw nsw i32 %conv.i.i, 1
  %arrayidx53407 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add50
  %12 = load i8, i8 addrspace(1)* %arrayidx46406, align 1, !tbaa !8
  %conv47 = zext i8 %12 to i32
  store i32 %conv47, i32 addrspace(3)* %arrayidx53407, align 4, !tbaa !9
  br label %if.else111

if.else55:                                        ; preds = %entry
  %cmp56 = icmp eq i32 %add, %conv.i.i
  br i1 %cmp56, label %if.then57, label %if.end99

if.then57:                                        ; preds = %if.else55
  %add58 = add nsw i32 %add15, %cols
  %idxprom59 = sext i32 %add58 to i64
  %arrayidx60398 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom59
  %13 = load i8, i8 addrspace(1)* %arrayidx60398, align 1, !tbaa !8
  %conv61 = zext i8 %13 to i32
  %add62 = add nuw nsw i32 %conv.i.i, 1
  %mul64 = mul nsw i32 %add62, %add16
  %add65 = add nuw nsw i32 %mul64, %add6
  %arrayidx67399 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add65
  store i32 %conv61, i32 addrspace(3)* %arrayidx67399, align 4, !tbaa !9
  %cmp68 = icmp eq i32 %4, 0
  br i1 %cmp68, label %if.then69, label %if.else81

if.then69:                                        ; preds = %if.then57
  %sub71 = add nsw i32 %add58, -1
  %idxprom72 = sext i32 %sub71 to i64
  %arrayidx73402 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom72
  %14 = load i8, i8 addrspace(1)* %arrayidx73402, align 1, !tbaa !8
  %conv74 = zext i8 %14 to i32
  %arrayidx80403 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %mul64
  store i32 %conv74, i32 addrspace(3)* %arrayidx80403, align 4, !tbaa !9
  br label %if.then101

if.else81:                                        ; preds = %if.then57
  %cmp82 = icmp eq i32 %add6, %conv.i.i
  br i1 %cmp82, label %if.then83, label %if.else111

if.then83:                                        ; preds = %if.else81
  %add85 = add nsw i32 %add58, 1
  %idxprom86 = sext i32 %add85 to i64
  %arrayidx87400 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom86
  %add93 = add nuw nsw i32 %mul64, %add62
  %arrayidx95401 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add93
  %15 = load i8, i8 addrspace(1)* %arrayidx87400, align 1, !tbaa !8
  %conv88 = zext i8 %15 to i32
  store i32 %conv88, i32 addrspace(3)* %arrayidx95401, align 4, !tbaa !9
  br label %if.else111

if.end99:                                         ; preds = %if.else55
  %cmp100 = icmp eq i32 %4, 0
  br i1 %cmp100, label %if.then101, label %if.else111

if.then101:                                       ; preds = %if.end99, %if.then69, %if.then30
  %sub102 = add nsw i32 %add15, -1
  %idxprom103 = sext i32 %sub102 to i64
  %arrayidx104396 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom103
  %16 = load i8, i8 addrspace(1)* %arrayidx104396, align 1, !tbaa !8
  %conv105 = zext i8 %16 to i32
  %arrayidx110397 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %mul17
  store i32 %conv105, i32 addrspace(3)* %arrayidx110397, align 4, !tbaa !9
  br label %if.end125

if.else111:                                       ; preds = %if.end99, %if.then83, %if.else81, %if.then42, %if.else
  %cmp112 = icmp eq i32 %add6, %conv.i.i
  br i1 %cmp112, label %if.then113, label %if.end125

if.then113:                                       ; preds = %if.else111
  %add114 = add nsw i32 %add15, 1
  %idxprom115 = sext i32 %add114 to i64
  %arrayidx116394 = getelementptr inbounds i8, i8 addrspace(1)* %data.coerce, i64 %idxprom115
  %add120 = add nuw nsw i32 %conv.i.i, 1
  %add121 = add nuw nsw i32 %add120, %mul17
  %arrayidx123395 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add121
  %17 = load i8, i8 addrspace(1)* %arrayidx116394, align 1, !tbaa !8
  %conv117 = zext i8 %17 to i32
  store i32 %conv117, i32 addrspace(3)* %arrayidx123395, align 4, !tbaa !9
  br label %if.end125

if.end125:                                        ; preds = %if.then113, %if.else111, %if.then101
  fence release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence acquire
  %18 = load i32, i32 addrspace(3)* %arrayidx20375, align 4, !tbaa !9
  %conv131 = trunc i32 %18 to i8
  %arrayidx133376 = getelementptr inbounds i8, i8 addrspace(1)* %theta.coerce, i64 %idxprom
  %19 = load i8, i8 addrspace(1)* %arrayidx133376, align 1, !tbaa !8
  %Pivot10 = icmp slt i8 %19, 45
  br i1 %Pivot10, label %NodeBlock, label %NodeBlock7

NodeBlock7:                                       ; preds = %if.end125
  %Pivot8 = icmp slt i8 %19, 90
  br i1 %Pivot8, label %LeafBlock3, label %LeafBlock5

LeafBlock5:                                       ; preds = %NodeBlock7
  %SwitchLeaf6 = icmp eq i8 %19, 90
  br i1 %SwitchLeaf6, label %sw.bb185, label %sw.epilog

LeafBlock3:                                       ; preds = %NodeBlock7
  %SwitchLeaf4 = icmp eq i8 %19, 45
  br i1 %SwitchLeaf4, label %sw.bb158, label %sw.epilog

NodeBlock:                                        ; preds = %if.end125
  %Pivot = icmp slt i8 %19, 0
  br i1 %Pivot, label %LeafBlock, label %LeafBlock1

LeafBlock1:                                       ; preds = %NodeBlock
  %SwitchLeaf2 = icmp eq i8 %19, 0
  br i1 %SwitchLeaf2, label %sw.bb, label %sw.epilog

LeafBlock:                                        ; preds = %NodeBlock
  %SwitchLeaf = icmp eq i8 %19, -121
  br i1 %SwitchLeaf, label %sw.bb210, label %sw.epilog

sw.bb:                                            ; preds = %LeafBlock1
  %conv135 = and i32 %18, 255
  %add139 = add nuw nsw i32 %add18, 1
  %arrayidx141389 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add139
  %20 = load i32, i32 addrspace(3)* %arrayidx141389, align 4, !tbaa !9
  %cmp142.not = icmp sgt i32 %conv135, %20
  br i1 %cmp142.not, label %lor.lhs.false, label %sw.epilog

lor.lhs.false:                                    ; preds = %sw.bb
  %sub147 = add nuw nsw i32 %mul17, %4
  %arrayidx149390 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %sub147
  %21 = load i32, i32 addrspace(3)* %arrayidx149390, align 4, !tbaa !9
  %cmp150.not = icmp sgt i32 %conv135, %21
  %spec.select = select i1 %cmp150.not, i8 %conv131, i8 0
  br label %sw.epilog

sw.bb158:                                         ; preds = %LeafBlock3
  %conv159 = and i32 %18, 255
  %mul162 = mul nuw nsw i32 %add16, %3
  %add163 = add nuw nsw i32 %4, 2
  %add164 = add nuw nsw i32 %add163, %mul162
  %arrayidx166385 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add164
  %22 = load i32, i32 addrspace(3)* %arrayidx166385, align 4, !tbaa !9
  %cmp167.not = icmp sgt i32 %conv159, %22
  br i1 %cmp167.not, label %lor.lhs.false168, label %sw.epilog

lor.lhs.false168:                                 ; preds = %sw.bb158
  %add170 = add nuw nsw i32 %3, 2
  %mul172 = mul nuw nsw i32 %add16, %add170
  %sub174 = add nuw nsw i32 %mul172, %4
  %arrayidx176386 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %sub174
  %23 = load i32, i32 addrspace(3)* %arrayidx176386, align 4, !tbaa !9
  %cmp177.not = icmp sgt i32 %conv159, %23
  %spec.select417 = select i1 %cmp177.not, i8 %conv131, i8 0
  br label %sw.epilog

sw.bb185:                                         ; preds = %LeafBlock5
  %conv186 = and i32 %18, 255
  %mul189 = mul nuw nsw i32 %add16, %3
  %add190 = add nuw nsw i32 %mul189, %add6
  %arrayidx192381 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add190
  %24 = load i32, i32 addrspace(3)* %arrayidx192381, align 4, !tbaa !9
  %cmp193.not = icmp sgt i32 %conv186, %24
  br i1 %cmp193.not, label %lor.lhs.false194, label %sw.epilog

lor.lhs.false194:                                 ; preds = %sw.bb185
  %add196 = add nuw nsw i32 %3, 2
  %mul198 = mul nuw nsw i32 %add16, %add196
  %add199 = add nuw nsw i32 %mul198, %add6
  %arrayidx201382 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add199
  %25 = load i32, i32 addrspace(3)* %arrayidx201382, align 4, !tbaa !9
  %cmp202.not = icmp sgt i32 %conv186, %25
  %spec.select418 = select i1 %cmp202.not, i8 %conv131, i8 0
  br label %sw.epilog

sw.bb210:                                         ; preds = %LeafBlock
  %conv211 = and i32 %18, 255
  %mul214 = mul nuw nsw i32 %add16, %3
  %sub216 = add nuw nsw i32 %mul214, %4
  %arrayidx218377 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %sub216
  %26 = load i32, i32 addrspace(3)* %arrayidx218377, align 4, !tbaa !9
  %cmp219.not = icmp sgt i32 %conv211, %26
  br i1 %cmp219.not, label %lor.lhs.false220, label %sw.epilog

lor.lhs.false220:                                 ; preds = %sw.bb210
  %add225 = add nuw nsw i32 %4, 2
  %add222 = add nuw nsw i32 %3, 2
  %mul224 = mul nuw nsw i32 %add16, %add222
  %add226 = add nuw nsw i32 %add225, %mul224
  %arrayidx228378 = getelementptr inbounds [324 x i32], [324 x i32] addrspace(3)* @_ZZ19non_max_supp_kernelPKhPhS0_iiE5l_mem, i32 0, i32 %add226
  %27 = load i32, i32 addrspace(3)* %arrayidx228378, align 4, !tbaa !9
  %cmp229.not = icmp sgt i32 %conv211, %27
  %spec.select419 = select i1 %cmp229.not, i8 %conv131, i8 0
  br label %sw.epilog

sw.epilog:                                        ; preds = %LeafBlock, %LeafBlock1, %LeafBlock3, %LeafBlock5, %lor.lhs.false220, %sw.bb210, %lor.lhs.false194, %sw.bb185, %lor.lhs.false168, %sw.bb158, %lor.lhs.false, %sw.bb
  %.sink = phi i8 [ 0, %sw.bb ], [ 0, %sw.bb158 ], [ 0, %sw.bb185 ], [ 0, %sw.bb210 ], [ %spec.select, %lor.lhs.false ], [ %spec.select417, %lor.lhs.false168 ], [ %spec.select418, %lor.lhs.false194 ], [ %spec.select419, %lor.lhs.false220 ], [ %conv131, %LeafBlock5 ], [ %conv131, %LeafBlock3 ], [ %conv131, %LeafBlock1 ], [ %conv131, %LeafBlock ]
  %arrayidx232380 = getelementptr inbounds i8, i8 addrspace(1)* %out.coerce, i64 %idxprom
  store i8 %.sink, i8 addrspace(1)* %arrayidx232380, align 1, !tbaa !8
  ret void
}

; Function Attrs: nounwind readnone speculatable willreturn
declare align 4 i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.y() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.x() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.y() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.x() #1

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
!3 = !{!4, !4, i64 0}
!4 = !{!"short", !5, i64 0}
!5 = !{!"omnipotent char", !6, i64 0}
!6 = !{!"Simple C++ TBAA"}
!7 = !{i32 0, i32 1024}
!8 = !{!5, !5, i64 0}
!9 = !{!10, !10, i64 0}
!10 = !{!"int", !5, i64 0}
