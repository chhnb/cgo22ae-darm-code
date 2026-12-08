; ModuleID = '/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/SRAD/srad.hip.cpp'
source_filename = "/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/SRAD/srad.hip.cpp"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

%"struct.__HIP_Coordinates<__HIP_BlockIdx>::X" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_GridDim>::Y" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_GridDim>::X" = type { i8 }

$_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1xE = comdat any

$_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1yE = comdat any

$_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1xE = comdat any

$_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1yE = comdat any

$_ZN17__HIP_CoordinatesI13__HIP_GridDimE1yE = comdat any

$_ZN17__HIP_CoordinatesI13__HIP_GridDimE1xE = comdat any

@_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1xE = weak protected local_unnamed_addr addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1yE = weak protected local_unnamed_addr addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1xE = weak protected local_unnamed_addr addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1yE = weak protected local_unnamed_addr addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y" undef, comdat, align 1
@_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_1PfS_S_S_S_S_iifE11temp_result = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5north = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5south = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4east = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4west = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZN17__HIP_CoordinatesI13__HIP_GridDimE1yE = weak protected local_unnamed_addr addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_GridDim>::Y" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI13__HIP_GridDimE1xE = weak protected local_unnamed_addr addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_GridDim>::X" undef, comdat, align 1
@_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE7south_c = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE6east_c = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE11c_cuda_temp = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE13c_cuda_result = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE4temp = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z11srad_cuda_1PfS_S_S_S_S_iif(float addrspace(1)* nocapture %0, float addrspace(1)* nocapture %1, float addrspace(1)* nocapture %2, float addrspace(1)* nocapture %3, float addrspace(1)* nocapture readonly %4, float addrspace(1)* nocapture %5, i32 %6, i32 %7, float %8) local_unnamed_addr #0 {
  %10 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %11 = tail call i32 @llvm.amdgcn.workgroup.id.y() #3
  %12 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !4
  %13 = tail call i32 @llvm.amdgcn.workitem.id.y() #3, !range !4
  %14 = shl nsw i32 %6, 4
  %15 = mul i32 %14, %11
  %16 = shl nsw i32 %10, 4
  %17 = add nsw i32 %15, %16
  %18 = mul nsw i32 %13, %6
  %19 = add nsw i32 %17, %18
  %20 = add nsw i32 %19, %12
  %21 = add i32 %17, %12
  %22 = sub i32 %21, %6
  %23 = add i32 %21, %14
  %24 = add nsw i32 %19, -1
  %25 = add nsw i32 %19, 16
  %26 = icmp sgt i32 %22, -1
  %27 = mul nsw i32 %7, %6
  %28 = icmp slt i32 %22, %27
  %29 = and i1 %26, %28
  br i1 %29, label %30, label %37

30:                                               ; preds = %9
  %31 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5north, i32 0, i32 %13, i32 %12
  %32 = bitcast float addrspace(3)* %31 to i32 addrspace(3)*
  %33 = zext i32 %22 to i64
  %34 = getelementptr inbounds float, float addrspace(1)* %4, i64 %33
  %35 = bitcast float addrspace(1)* %34 to i32 addrspace(1)*
  %36 = load i32, i32 addrspace(1)* %35, align 4, !tbaa !5
  store i32 %36, i32 addrspace(3)* %32, align 4, !tbaa !5
  br label %37

37:                                               ; preds = %30, %9
  %38 = icmp sgt i32 %23, -1
  %39 = icmp slt i32 %23, %27
  %40 = and i1 %38, %39
  br i1 %40, label %41, label %48

41:                                               ; preds = %37
  %42 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5south, i32 0, i32 %13, i32 %12
  %43 = bitcast float addrspace(3)* %42 to i32 addrspace(3)*
  %44 = zext i32 %23 to i64
  %45 = getelementptr inbounds float, float addrspace(1)* %4, i64 %44
  %46 = bitcast float addrspace(1)* %45 to i32 addrspace(1)*
  %47 = load i32, i32 addrspace(1)* %46, align 4, !tbaa !5
  store i32 %47, i32 addrspace(3)* %43, align 4, !tbaa !5
  br label %48

48:                                               ; preds = %41, %37
  %49 = icmp eq i32 %11, 0
  br i1 %49, label %50, label %53

50:                                               ; preds = %48
  %51 = add nsw i32 %16, %12
  %52 = sext i32 %51 to i64
  br label %75

53:                                               ; preds = %48
  %54 = tail call align 4 dereferenceable(64) i8 addrspace(4)* @llvm.amdgcn.dispatch.ptr() #3
  %55 = getelementptr inbounds i8, i8 addrspace(4)* %54, i64 16
  %56 = bitcast i8 addrspace(4)* %55 to i32 addrspace(4)*
  %57 = load i32, i32 addrspace(4)* %56, align 8, !tbaa !9
  %58 = getelementptr i8, i8 addrspace(4)* %54, i64 6
  %59 = bitcast i8 addrspace(4)* %58 to i16 addrspace(4)*
  %60 = load i16, i16 addrspace(4)* %59, align 2, !range !18, !invariant.load !19
  %61 = zext i16 %60 to i32
  %62 = udiv i32 %57, %61
  %63 = mul i32 %62, %61
  %64 = icmp ugt i32 %57, %63
  %65 = zext i1 %64 to i32
  %66 = add i32 %62, -1
  %67 = add i32 %66, %65
  %68 = icmp eq i32 %11, %67
  br i1 %68, label %69, label %83

69:                                               ; preds = %53
  %70 = mul nsw i32 %6, 15
  %71 = add i32 %16, %12
  %72 = add i32 %71, %70
  %73 = add i32 %72, %15
  %74 = zext i32 %73 to i64
  br label %75

75:                                               ; preds = %50, %69
  %76 = phi i64 [ %74, %69 ], [ %52, %50 ]
  %77 = phi [16 x [16 x float]] addrspace(3)* [ @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5south, %69 ], [ @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5north, %50 ]
  %78 = getelementptr inbounds float, float addrspace(1)* %4, i64 %76
  %79 = bitcast float addrspace(1)* %78 to i32 addrspace(1)*
  %80 = load i32, i32 addrspace(1)* %79, align 4, !tbaa !5
  %81 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* %77, i32 0, i32 %13, i32 %12
  %82 = bitcast float addrspace(3)* %81 to i32 addrspace(3)*
  store i32 %80, i32 addrspace(3)* %82, align 4, !tbaa !5
  br label %83

83:                                               ; preds = %75, %53
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %84 = icmp slt i32 %19, 1
  %85 = icmp sgt i32 %19, %27
  %86 = or i1 %84, %85
  br i1 %86, label %94, label %87

87:                                               ; preds = %83
  %88 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4west, i32 0, i32 %13, i32 %12
  %89 = bitcast float addrspace(3)* %88 to i32 addrspace(3)*
  %90 = sext i32 %24 to i64
  %91 = getelementptr inbounds float, float addrspace(1)* %4, i64 %90
  %92 = bitcast float addrspace(1)* %91 to i32 addrspace(1)*
  %93 = load i32, i32 addrspace(1)* %92, align 4, !tbaa !5
  store i32 %93, i32 addrspace(3)* %89, align 4, !tbaa !5
  br label %94

94:                                               ; preds = %87, %83
  %95 = icmp sgt i32 %19, -17
  %96 = icmp slt i32 %25, %27
  %97 = and i1 %95, %96
  br i1 %97, label %98, label %105

98:                                               ; preds = %94
  %99 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4east, i32 0, i32 %13, i32 %12
  %100 = bitcast float addrspace(3)* %99 to i32 addrspace(3)*
  %101 = sext i32 %25 to i64
  %102 = getelementptr inbounds float, float addrspace(1)* %4, i64 %101
  %103 = bitcast float addrspace(1)* %102 to i32 addrspace(1)*
  %104 = load i32, i32 addrspace(1)* %103, align 4, !tbaa !5
  store i32 %104, i32 addrspace(3)* %100, align 4, !tbaa !5
  br label %105

105:                                              ; preds = %98, %94
  %106 = icmp eq i32 %10, 0
  br i1 %106, label %107, label %115

107:                                              ; preds = %105
  %108 = add nsw i32 %15, %18
  %109 = sext i32 %108 to i64
  %110 = getelementptr inbounds float, float addrspace(1)* %4, i64 %109
  %111 = bitcast float addrspace(1)* %110 to i32 addrspace(1)*
  %112 = load i32, i32 addrspace(1)* %111, align 4, !tbaa !5
  %113 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4west, i32 0, i32 %13, i32 %12
  %114 = bitcast float addrspace(3)* %113 to i32 addrspace(3)*
  store i32 %112, i32 addrspace(3)* %114, align 4, !tbaa !5
  br label %142

115:                                              ; preds = %105
  %116 = tail call align 4 dereferenceable(64) i8 addrspace(4)* @llvm.amdgcn.dispatch.ptr() #3
  %117 = getelementptr inbounds i8, i8 addrspace(4)* %116, i64 12
  %118 = bitcast i8 addrspace(4)* %117 to i32 addrspace(4)*
  %119 = load i32, i32 addrspace(4)* %118, align 4, !tbaa !20
  %120 = getelementptr i8, i8 addrspace(4)* %116, i64 4
  %121 = bitcast i8 addrspace(4)* %120 to i16 addrspace(4)*
  %122 = load i16, i16 addrspace(4)* %121, align 4, !range !18, !invariant.load !19
  %123 = zext i16 %122 to i32
  %124 = udiv i32 %119, %123
  %125 = mul i32 %124, %123
  %126 = icmp ugt i32 %119, %125
  %127 = zext i1 %126 to i32
  %128 = add i32 %124, %127
  %129 = add i32 %128, -1
  %130 = icmp eq i32 %10, %129
  br i1 %130, label %131, label %142

131:                                              ; preds = %115
  %132 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4east, i32 0, i32 %13, i32 %12
  %133 = bitcast float addrspace(3)* %132 to i32 addrspace(3)*
  %134 = shl i32 %128, 4
  %135 = add i32 %15, %18
  %136 = add i32 %135, -1
  %137 = add i32 %136, %134
  %138 = zext i32 %137 to i64
  %139 = getelementptr inbounds float, float addrspace(1)* %4, i64 %138
  %140 = bitcast float addrspace(1)* %139 to i32 addrspace(1)*
  %141 = load i32, i32 addrspace(1)* %140, align 4, !tbaa !5
  store i32 %141, i32 addrspace(3)* %133, align 4, !tbaa !5
  br label %142

142:                                              ; preds = %115, %131, %107
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %143 = sext i32 %20 to i64
  %144 = getelementptr inbounds float, float addrspace(1)* %4, i64 %143
  %145 = bitcast float addrspace(1)* %144 to i32 addrspace(1)*
  %146 = load i32, i32 addrspace(1)* %145, align 4, !tbaa !5
  %147 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %13, i32 %12
  %148 = bitcast float addrspace(3)* %147 to i32 addrspace(3)*
  store i32 %146, i32 addrspace(3)* %148, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %149 = load float, float addrspace(3)* %147, align 4, !tbaa !5
  %150 = icmp eq i32 %13, 0
  %151 = icmp eq i32 %12, 0
  %152 = or i32 %13, %12
  %153 = icmp eq i32 %152, 0
  br i1 %153, label %154, label %159

154:                                              ; preds = %142
  %155 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5north, i32 0, i32 %13, i32 %12
  %156 = getelementptr [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 1, i32 %12
  %157 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4west, i32 0, i32 %13, i32 %12
  %158 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %13, i32 1
  br label %207

159:                                              ; preds = %142
  %160 = icmp eq i32 %12, 15
  %161 = and i1 %150, %160
  br i1 %161, label %207, label %162

162:                                              ; preds = %159
  %163 = icmp eq i32 %13, 15
  %164 = and i1 %163, %160
  br i1 %164, label %207, label %165

165:                                              ; preds = %162
  %166 = and i1 %163, %151
  br i1 %166, label %207, label %167

167:                                              ; preds = %165
  br i1 %150, label %168, label %175

168:                                              ; preds = %167
  %169 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5north, i32 0, i32 0, i32 %12
  %170 = getelementptr [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 1, i32 %12
  %171 = add nsw i32 %12, -1
  %172 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 0, i32 %171
  %173 = add nuw nsw i32 %12, 1
  %174 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 0, i32 %173
  br label %207

175:                                              ; preds = %167
  br i1 %160, label %176, label %183

176:                                              ; preds = %175
  %177 = add nsw i32 %13, -1
  %178 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %177, i32 15
  %179 = add nuw nsw i32 %13, 1
  %180 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %179, i32 15
  %181 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %13, i32 14
  %182 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4east, i32 0, i32 %13, i32 15
  br label %207

183:                                              ; preds = %175
  br i1 %163, label %184, label %191

184:                                              ; preds = %183
  %185 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 14, i32 %12
  %186 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5south, i32 0, i32 15, i32 %12
  %187 = add nsw i32 %12, -1
  %188 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 15, i32 %187
  %189 = add nuw nsw i32 %12, 1
  %190 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 15, i32 %189
  br label %207

191:                                              ; preds = %183
  %192 = add nsw i32 %13, -1
  br i1 %151, label %193, label %199

193:                                              ; preds = %191
  %194 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %192, i32 0
  %195 = add nuw nsw i32 %13, 1
  %196 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %195, i32 0
  %197 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4west, i32 0, i32 %13, i32 0
  %198 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %13, i32 1
  br label %207

199:                                              ; preds = %191
  %200 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %192, i32 %12
  %201 = add nuw nsw i32 %13, 1
  %202 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %201, i32 %12
  %203 = add nsw i32 %12, -1
  %204 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %13, i32 %203
  %205 = add nuw nsw i32 %12, 1
  %206 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 %13, i32 %205
  br label %207

207:                                              ; preds = %165, %162, %159, %176, %193, %199, %184, %168, %154
  %208 = phi float addrspace(3)* [ %156, %154 ], [ %170, %168 ], [ %180, %176 ], [ %186, %184 ], [ %196, %193 ], [ %202, %199 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 1, i32 15), %159 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5south, i32 0, i32 15, i32 15), %162 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5south, i32 0, i32 15, i32 0), %165 ]
  %209 = phi float addrspace(3)* [ %158, %154 ], [ %174, %168 ], [ %182, %176 ], [ %190, %184 ], [ %198, %193 ], [ %206, %199 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4east, i32 0, i32 0, i32 15), %159 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4east, i32 0, i32 15, i32 15), %162 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 15, i32 1), %165 ]
  %210 = phi float addrspace(3)* [ %157, %154 ], [ %172, %168 ], [ %181, %176 ], [ %188, %184 ], [ %197, %193 ], [ %204, %199 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 0, i32 14), %159 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 15, i32 14), %162 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4west, i32 0, i32 15, i32 0), %165 ]
  %211 = phi float addrspace(3)* [ %155, %154 ], [ %169, %168 ], [ %178, %176 ], [ %185, %184 ], [ %194, %193 ], [ %200, %199 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE5north, i32 0, i32 0, i32 15), %159 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 14, i32 15), %162 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE4temp, i32 0, i32 14, i32 0), %165 ]
  %212 = load float, float addrspace(3)* %211, align 4, !tbaa !5
  %213 = fsub contract float %212, %149
  %214 = load float, float addrspace(3)* %210, align 4, !tbaa !5
  %215 = fsub contract float %214, %149
  %216 = load float, float addrspace(3)* %209, align 4, !tbaa !5
  %217 = fsub contract float %216, %149
  %218 = load float, float addrspace(3)* %208, align 4, !tbaa !5
  %219 = fsub contract float %218, %149
  %220 = fmul contract float %213, %213
  %221 = fmul contract float %219, %219
  %222 = fadd contract float %220, %221
  %223 = fmul contract float %215, %215
  %224 = fadd contract float %223, %222
  %225 = fmul contract float %217, %217
  %226 = fadd contract float %225, %224
  %227 = fmul contract float %149, %149
  %228 = fdiv contract float %226, %227
  %229 = fadd contract float %213, %219
  %230 = fadd contract float %215, %229
  %231 = fadd contract float %217, %230
  %232 = fdiv contract float %231, %149
  %233 = fpext float %228 to double
  %234 = fmul contract double %233, 5.000000e-01
  %235 = fmul contract float %232, %232
  %236 = fpext float %235 to double
  %237 = fmul contract double %236, 6.250000e-02
  %238 = fsub contract double %234, %237
  %239 = fptrunc double %238 to float
  %240 = fpext float %232 to double
  %241 = fmul contract double %240, 2.500000e-01
  %242 = fadd contract double %241, 1.000000e+00
  %243 = fptrunc double %242 to float
  %244 = fmul contract float %243, %243
  %245 = fdiv contract float %239, %244
  %246 = fsub contract float %245, %8
  %247 = fadd contract float %8, 1.000000e+00
  %248 = fmul contract float %247, %8
  %249 = fdiv contract float %246, %248
  %250 = fpext float %249 to double
  %251 = fadd contract double %250, 1.000000e+00
  %252 = fdiv contract double 1.000000e+00, %251
  %253 = fptrunc double %252 to float
  %254 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_1PfS_S_S_S_S_iifE11temp_result, i32 0, i32 %13, i32 %12
  store float %253, float addrspace(3)* %254, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %255 = bitcast float addrspace(3)* %254 to i32 addrspace(3)*
  %256 = load i32, i32 addrspace(3)* %255, align 4, !tbaa !5
  %257 = getelementptr inbounds float, float addrspace(1)* %5, i64 %143
  %258 = bitcast float addrspace(1)* %257 to i32 addrspace(1)*
  store i32 %256, i32 addrspace(1)* %258, align 4, !tbaa !5
  %259 = getelementptr inbounds float, float addrspace(1)* %0, i64 %143
  store float %217, float addrspace(1)* %259, align 4, !tbaa !5
  %260 = getelementptr inbounds float, float addrspace(1)* %1, i64 %143
  store float %215, float addrspace(1)* %260, align 4, !tbaa !5
  %261 = getelementptr inbounds float, float addrspace(1)* %3, i64 %143
  store float %219, float addrspace(1)* %261, align 4, !tbaa !5
  %262 = getelementptr inbounds float, float addrspace(1)* %2, i64 %143
  store float %213, float addrspace(1)* %262, align 4, !tbaa !5
  ret void
}

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z11srad_cuda_2PfS_S_S_S_S_iiff(float addrspace(1)* nocapture readonly %0, float addrspace(1)* nocapture readonly %1, float addrspace(1)* nocapture readonly %2, float addrspace(1)* nocapture readonly %3, float addrspace(1)* nocapture %4, float addrspace(1)* nocapture readonly %5, i32 %6, i32 %7, float %8, float %9) local_unnamed_addr #0 {
  %11 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %12 = tail call i32 @llvm.amdgcn.workgroup.id.y() #3
  %13 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !4
  %14 = tail call i32 @llvm.amdgcn.workitem.id.y() #3, !range !4
  %15 = shl nsw i32 %6, 4
  %16 = mul i32 %15, %12
  %17 = shl nsw i32 %11, 4
  %18 = add nsw i32 %16, %17
  %19 = mul nsw i32 %14, %6
  %20 = add nsw i32 %18, %19
  %21 = add nsw i32 %20, %13
  %22 = add i32 %15, %13
  %23 = add i32 %22, %18
  %24 = add nsw i32 %20, 16
  %25 = sext i32 %21 to i64
  %26 = getelementptr inbounds float, float addrspace(1)* %4, i64 %25
  %27 = bitcast float addrspace(1)* %26 to i32 addrspace(1)*
  %28 = load i32, i32 addrspace(1)* %27, align 4, !tbaa !5
  %29 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE4temp, i32 0, i32 %14, i32 %13
  %30 = bitcast float addrspace(3)* %29 to i32 addrspace(3)*
  store i32 %28, i32 addrspace(3)* %30, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %31 = icmp sgt i32 %23, -1
  %32 = mul nsw i32 %7, %6
  %33 = icmp slt i32 %23, %32
  %34 = and i1 %31, %33
  br i1 %34, label %35, label %42

35:                                               ; preds = %10
  %36 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE7south_c, i32 0, i32 %14, i32 %13
  %37 = bitcast float addrspace(3)* %36 to i32 addrspace(3)*
  %38 = zext i32 %23 to i64
  %39 = getelementptr inbounds float, float addrspace(1)* %5, i64 %38
  %40 = bitcast float addrspace(1)* %39 to i32 addrspace(1)*
  %41 = load i32, i32 addrspace(1)* %40, align 4, !tbaa !5
  store i32 %41, i32 addrspace(3)* %37, align 4, !tbaa !5
  br label %42

42:                                               ; preds = %35, %10
  %43 = tail call align 4 dereferenceable(64) i8 addrspace(4)* @llvm.amdgcn.dispatch.ptr() #3
  %44 = getelementptr inbounds i8, i8 addrspace(4)* %43, i64 16
  %45 = bitcast i8 addrspace(4)* %44 to i32 addrspace(4)*
  %46 = load i32, i32 addrspace(4)* %45, align 8, !tbaa !9
  %47 = getelementptr i8, i8 addrspace(4)* %43, i64 6
  %48 = bitcast i8 addrspace(4)* %47 to i16 addrspace(4)*
  %49 = load i16, i16 addrspace(4)* %48, align 2, !range !18, !invariant.load !19
  %50 = zext i16 %49 to i32
  %51 = udiv i32 %46, %50
  %52 = mul i32 %51, %50
  %53 = icmp ugt i32 %46, %52
  %54 = zext i1 %53 to i32
  %55 = add i32 %51, -1
  %56 = add i32 %55, %54
  %57 = icmp eq i32 %12, %56
  br i1 %57, label %58, label %69

58:                                               ; preds = %42
  %59 = mul nsw i32 %6, 15
  %60 = add i32 %17, %13
  %61 = add i32 %60, %59
  %62 = add i32 %61, %16
  %63 = zext i32 %62 to i64
  %64 = getelementptr inbounds float, float addrspace(1)* %5, i64 %63
  %65 = bitcast float addrspace(1)* %64 to i32 addrspace(1)*
  %66 = load i32, i32 addrspace(1)* %65, align 4, !tbaa !5
  %67 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE7south_c, i32 0, i32 %14, i32 %13
  %68 = bitcast float addrspace(3)* %67 to i32 addrspace(3)*
  store i32 %66, i32 addrspace(3)* %68, align 4, !tbaa !5
  br label %69

69:                                               ; preds = %58, %42
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %70 = icmp sgt i32 %20, -17
  %71 = icmp slt i32 %24, %32
  %72 = and i1 %70, %71
  br i1 %72, label %73, label %80

73:                                               ; preds = %69
  %74 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE6east_c, i32 0, i32 %14, i32 %13
  %75 = bitcast float addrspace(3)* %74 to i32 addrspace(3)*
  %76 = sext i32 %24 to i64
  %77 = getelementptr inbounds float, float addrspace(1)* %5, i64 %76
  %78 = bitcast float addrspace(1)* %77 to i32 addrspace(1)*
  %79 = load i32, i32 addrspace(1)* %78, align 4, !tbaa !5
  store i32 %79, i32 addrspace(3)* %75, align 4, !tbaa !5
  br label %80

80:                                               ; preds = %73, %69
  %81 = getelementptr inbounds i8, i8 addrspace(4)* %43, i64 12
  %82 = bitcast i8 addrspace(4)* %81 to i32 addrspace(4)*
  %83 = load i32, i32 addrspace(4)* %82, align 4, !tbaa !20
  %84 = getelementptr i8, i8 addrspace(4)* %43, i64 4
  %85 = bitcast i8 addrspace(4)* %84 to i16 addrspace(4)*
  %86 = load i16, i16 addrspace(4)* %85, align 4, !range !18, !invariant.load !19
  %87 = zext i16 %86 to i32
  %88 = udiv i32 %83, %87
  %89 = mul i32 %88, %87
  %90 = icmp ugt i32 %83, %89
  %91 = zext i1 %90 to i32
  %92 = add i32 %88, %91
  %93 = add i32 %92, -1
  %94 = icmp eq i32 %11, %93
  br i1 %94, label %95, label %106

95:                                               ; preds = %80
  %96 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE6east_c, i32 0, i32 %14, i32 %13
  %97 = bitcast float addrspace(3)* %96 to i32 addrspace(3)*
  %98 = shl i32 %92, 4
  %99 = add i32 %19, -1
  %100 = add i32 %99, %16
  %101 = add i32 %100, %98
  %102 = zext i32 %101 to i64
  %103 = getelementptr inbounds float, float addrspace(1)* %5, i64 %102
  %104 = bitcast float addrspace(1)* %103 to i32 addrspace(1)*
  %105 = load i32, i32 addrspace(1)* %104, align 4, !tbaa !5
  store i32 %105, i32 addrspace(3)* %97, align 4, !tbaa !5
  br label %106

106:                                              ; preds = %95, %80
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %107 = getelementptr inbounds float, float addrspace(1)* %5, i64 %25
  %108 = bitcast float addrspace(1)* %107 to i32 addrspace(1)*
  %109 = load i32, i32 addrspace(1)* %108, align 4, !tbaa !5
  %110 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE11c_cuda_temp, i32 0, i32 %14, i32 %13
  %111 = bitcast float addrspace(3)* %110 to i32 addrspace(3)*
  store i32 %109, i32 addrspace(3)* %111, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %112 = load float, float addrspace(3)* %110, align 4, !tbaa !5
  %113 = icmp eq i32 %14, 15
  %114 = icmp eq i32 %13, 15
  %115 = and i1 %113, %114
  br i1 %115, label %131, label %116

116:                                              ; preds = %106
  br i1 %114, label %117, label %121

117:                                              ; preds = %116
  %118 = add nuw nsw i32 %14, 1
  %119 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE11c_cuda_temp, i32 0, i32 %118, i32 15
  %120 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE6east_c, i32 0, i32 %14, i32 15
  br label %131

121:                                              ; preds = %116
  br i1 %113, label %122, label %126

122:                                              ; preds = %121
  %123 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE7south_c, i32 0, i32 15, i32 %13
  %124 = add nuw nsw i32 %13, 1
  %125 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE11c_cuda_temp, i32 0, i32 15, i32 %124
  br label %131

126:                                              ; preds = %121
  %127 = add nuw nsw i32 %14, 1
  %128 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE11c_cuda_temp, i32 0, i32 %127, i32 %13
  %129 = add nuw nsw i32 %13, 1
  %130 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE11c_cuda_temp, i32 0, i32 %14, i32 %129
  br label %131

131:                                              ; preds = %106, %117, %126, %122
  %132 = phi float addrspace(3)* [ %119, %117 ], [ %123, %122 ], [ %128, %126 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE7south_c, i32 0, i32 15, i32 15), %106 ]
  %133 = phi float addrspace(3)* [ %120, %117 ], [ %125, %122 ], [ %130, %126 ], [ getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE6east_c, i32 0, i32 15, i32 15), %106 ]
  %134 = load float, float addrspace(3)* %133, align 4, !tbaa !5
  %135 = load float, float addrspace(3)* %132, align 4, !tbaa !5
  %136 = getelementptr inbounds float, float addrspace(1)* %2, i64 %25
  %137 = load float, float addrspace(1)* %136, align 4, !tbaa !5
  %138 = fmul contract float %112, %137
  %139 = getelementptr inbounds float, float addrspace(1)* %3, i64 %25
  %140 = load float, float addrspace(1)* %139, align 4, !tbaa !5
  %141 = fmul contract float %135, %140
  %142 = fadd contract float %138, %141
  %143 = getelementptr inbounds float, float addrspace(1)* %1, i64 %25
  %144 = load float, float addrspace(1)* %143, align 4, !tbaa !5
  %145 = fmul contract float %112, %144
  %146 = fadd contract float %142, %145
  %147 = getelementptr inbounds float, float addrspace(1)* %0, i64 %25
  %148 = load float, float addrspace(1)* %147, align 4, !tbaa !5
  %149 = fmul contract float %134, %148
  %150 = fadd contract float %146, %149
  %151 = load float, float addrspace(3)* %29, align 4, !tbaa !5
  %152 = fpext float %151 to double
  %153 = fpext float %8 to double
  %154 = fmul contract double %153, 2.500000e-01
  %155 = fpext float %150 to double
  %156 = fmul contract double %154, %155
  %157 = fadd contract double %156, %152
  %158 = fptrunc double %157 to float
  %159 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ11srad_cuda_2PfS_S_S_S_S_iiffE13c_cuda_result, i32 0, i32 %14, i32 %13
  store float %158, float addrspace(3)* %159, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %160 = bitcast float addrspace(3)* %159 to i32 addrspace(3)*
  %161 = load i32, i32 addrspace(3)* %160, align 4, !tbaa !5
  store i32 %161, i32 addrspace(1)* %27, align 4, !tbaa !5
  ret void
}

; Function Attrs: convergent nounwind willreturn
declare void @llvm.amdgcn.s.barrier() #1

; Function Attrs: nounwind readnone speculatable willreturn
declare align 4 i8 addrspace(4)* @llvm.amdgcn.dispatch.ptr() #2

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.x() #2

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.y() #2

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.x() #2

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.y() #2

attributes #0 = { convergent norecurse nounwind "amdgpu-flat-work-group-size"="1,1024" "amdgpu-implicitarg-num-bytes"="56" "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "uniform-work-group-size"="true" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #1 = { convergent nounwind willreturn }
attributes #2 = { nounwind readnone speculatable willreturn }
attributes #3 = { nounwind }

!llvm.module.flags = !{!0, !1}
!opencl.ocl.version = !{!2}
!llvm.ident = !{!3}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"PIC Level", i32 1}
!2 = !{i32 2, i32 0}
!3 = !{!"clang version 12.0.0 (https://github.com/RadeonOpenCompute/llvm-project roc-4.2.0 21161 b204d7f0cae65b6cd4446eec50fc1fb675d582af)"}
!4 = !{i32 0, i32 1024}
!5 = !{!6, !6, i64 0}
!6 = !{!"float", !7, i64 0}
!7 = !{!"omnipotent char", !8, i64 0}
!8 = !{!"Simple C++ TBAA"}
!9 = !{!10, !14, i64 16}
!10 = !{!"hsa_kernel_dispatch_packet_s", !11, i64 0, !11, i64 2, !11, i64 4, !11, i64 6, !11, i64 8, !11, i64 10, !14, i64 12, !14, i64 16, !14, i64 20, !14, i64 24, !14, i64 28, !15, i64 32, !16, i64 40, !15, i64 48, !17, i64 56}
!11 = !{!"short", !12, i64 0}
!12 = !{!"omnipotent char", !13, i64 0}
!13 = !{!"Simple C/C++ TBAA"}
!14 = !{!"int", !12, i64 0}
!15 = !{!"long", !12, i64 0}
!16 = !{!"any pointer", !12, i64 0}
!17 = !{!"hsa_signal_s", !15, i64 0}
!18 = !{i16 1, i16 1025}
!19 = !{}
!20 = !{!10, !14, i64 12}
