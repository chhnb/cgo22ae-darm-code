; ModuleID = '/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/LUD/lud_kernel.hip.cpp'
source_filename = "/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/LUD/lud_kernel.hip.cpp"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

@_ZZ12lud_diagonalPfiiE6shadow = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ13lud_perimeterPfiiE3dia = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ13lud_perimeterPfiiE8peri_row = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ13lud_perimeterPfiiE8peri_col = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ12lud_internalPfiiE8peri_row = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16
@_ZZ12lud_internalPfiiE8peri_col = internal unnamed_addr addrspace(3) global [16 x [16 x float]] undef, align 16

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z12lud_diagonalPfii(float addrspace(1)* nocapture %0, i32 %1, i32 %2) local_unnamed_addr #0 {
  %4 = mul nsw i32 %2, %1
  %5 = add nsw i32 %4, %2
  %6 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !4
  %7 = zext i32 %6 to i64
  %8 = sext i32 %5 to i64
  %9 = add nsw i64 %8, %7
  %10 = getelementptr inbounds float, float addrspace(1)* %0, i64 %9
  %11 = bitcast float addrspace(1)* %10 to i32 addrspace(1)*
  %12 = load i32, i32 addrspace(1)* %11, align 4, !tbaa !5
  %13 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %14 = bitcast float addrspace(3)* %13 to i32 addrspace(3)*
  store i32 %12, i32 addrspace(3)* %14, align 4, !tbaa !5
  %15 = add nsw i32 %5, %1
  %16 = sext i32 %15 to i64
  %17 = add nsw i64 %16, %7
  %18 = getelementptr inbounds float, float addrspace(1)* %0, i64 %17
  %19 = bitcast float addrspace(1)* %18 to i32 addrspace(1)*
  %20 = load i32, i32 addrspace(1)* %19, align 4, !tbaa !5
  %21 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %22 = bitcast float addrspace(3)* %21 to i32 addrspace(3)*
  store i32 %20, i32 addrspace(3)* %22, align 4, !tbaa !5
  %23 = add nsw i32 %15, %1
  %24 = sext i32 %23 to i64
  %25 = add nsw i64 %24, %7
  %26 = getelementptr inbounds float, float addrspace(1)* %0, i64 %25
  %27 = bitcast float addrspace(1)* %26 to i32 addrspace(1)*
  %28 = load i32, i32 addrspace(1)* %27, align 4, !tbaa !5
  %29 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %30 = bitcast float addrspace(3)* %29 to i32 addrspace(3)*
  store i32 %28, i32 addrspace(3)* %30, align 4, !tbaa !5
  %31 = add nsw i32 %23, %1
  %32 = sext i32 %31 to i64
  %33 = add nsw i64 %32, %7
  %34 = getelementptr inbounds float, float addrspace(1)* %0, i64 %33
  %35 = bitcast float addrspace(1)* %34 to i32 addrspace(1)*
  %36 = load i32, i32 addrspace(1)* %35, align 4, !tbaa !5
  %37 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %38 = bitcast float addrspace(3)* %37 to i32 addrspace(3)*
  store i32 %36, i32 addrspace(3)* %38, align 4, !tbaa !5
  %39 = add nsw i32 %31, %1
  %40 = sext i32 %39 to i64
  %41 = add nsw i64 %40, %7
  %42 = getelementptr inbounds float, float addrspace(1)* %0, i64 %41
  %43 = bitcast float addrspace(1)* %42 to i32 addrspace(1)*
  %44 = load i32, i32 addrspace(1)* %43, align 4, !tbaa !5
  %45 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %46 = bitcast float addrspace(3)* %45 to i32 addrspace(3)*
  store i32 %44, i32 addrspace(3)* %46, align 4, !tbaa !5
  %47 = add nsw i32 %39, %1
  %48 = sext i32 %47 to i64
  %49 = add nsw i64 %48, %7
  %50 = getelementptr inbounds float, float addrspace(1)* %0, i64 %49
  %51 = bitcast float addrspace(1)* %50 to i32 addrspace(1)*
  %52 = load i32, i32 addrspace(1)* %51, align 4, !tbaa !5
  %53 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %54 = bitcast float addrspace(3)* %53 to i32 addrspace(3)*
  store i32 %52, i32 addrspace(3)* %54, align 4, !tbaa !5
  %55 = add nsw i32 %47, %1
  %56 = sext i32 %55 to i64
  %57 = add nsw i64 %56, %7
  %58 = getelementptr inbounds float, float addrspace(1)* %0, i64 %57
  %59 = bitcast float addrspace(1)* %58 to i32 addrspace(1)*
  %60 = load i32, i32 addrspace(1)* %59, align 4, !tbaa !5
  %61 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %62 = bitcast float addrspace(3)* %61 to i32 addrspace(3)*
  store i32 %60, i32 addrspace(3)* %62, align 4, !tbaa !5
  %63 = add nsw i32 %55, %1
  %64 = sext i32 %63 to i64
  %65 = add nsw i64 %64, %7
  %66 = getelementptr inbounds float, float addrspace(1)* %0, i64 %65
  %67 = bitcast float addrspace(1)* %66 to i32 addrspace(1)*
  %68 = load i32, i32 addrspace(1)* %67, align 4, !tbaa !5
  %69 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %70 = bitcast float addrspace(3)* %69 to i32 addrspace(3)*
  store i32 %68, i32 addrspace(3)* %70, align 4, !tbaa !5
  %71 = add nsw i32 %63, %1
  %72 = sext i32 %71 to i64
  %73 = add nsw i64 %72, %7
  %74 = getelementptr inbounds float, float addrspace(1)* %0, i64 %73
  %75 = bitcast float addrspace(1)* %74 to i32 addrspace(1)*
  %76 = load i32, i32 addrspace(1)* %75, align 4, !tbaa !5
  %77 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %78 = bitcast float addrspace(3)* %77 to i32 addrspace(3)*
  store i32 %76, i32 addrspace(3)* %78, align 4, !tbaa !5
  %79 = add nsw i32 %71, %1
  %80 = sext i32 %79 to i64
  %81 = add nsw i64 %80, %7
  %82 = getelementptr inbounds float, float addrspace(1)* %0, i64 %81
  %83 = bitcast float addrspace(1)* %82 to i32 addrspace(1)*
  %84 = load i32, i32 addrspace(1)* %83, align 4, !tbaa !5
  %85 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %86 = bitcast float addrspace(3)* %85 to i32 addrspace(3)*
  store i32 %84, i32 addrspace(3)* %86, align 4, !tbaa !5
  %87 = add nsw i32 %79, %1
  %88 = sext i32 %87 to i64
  %89 = add nsw i64 %88, %7
  %90 = getelementptr inbounds float, float addrspace(1)* %0, i64 %89
  %91 = bitcast float addrspace(1)* %90 to i32 addrspace(1)*
  %92 = load i32, i32 addrspace(1)* %91, align 4, !tbaa !5
  %93 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 %6
  %94 = bitcast float addrspace(3)* %93 to i32 addrspace(3)*
  store i32 %92, i32 addrspace(3)* %94, align 4, !tbaa !5
  %95 = add nsw i32 %87, %1
  %96 = sext i32 %95 to i64
  %97 = add nsw i64 %96, %7
  %98 = getelementptr inbounds float, float addrspace(1)* %0, i64 %97
  %99 = bitcast float addrspace(1)* %98 to i32 addrspace(1)*
  %100 = load i32, i32 addrspace(1)* %99, align 4, !tbaa !5
  %101 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 %6
  %102 = bitcast float addrspace(3)* %101 to i32 addrspace(3)*
  store i32 %100, i32 addrspace(3)* %102, align 4, !tbaa !5
  %103 = add nsw i32 %95, %1
  %104 = sext i32 %103 to i64
  %105 = add nsw i64 %104, %7
  %106 = getelementptr inbounds float, float addrspace(1)* %0, i64 %105
  %107 = bitcast float addrspace(1)* %106 to i32 addrspace(1)*
  %108 = load i32, i32 addrspace(1)* %107, align 4, !tbaa !5
  %109 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 %6
  %110 = bitcast float addrspace(3)* %109 to i32 addrspace(3)*
  store i32 %108, i32 addrspace(3)* %110, align 4, !tbaa !5
  %111 = add nsw i32 %103, %1
  %112 = sext i32 %111 to i64
  %113 = add nsw i64 %112, %7
  %114 = getelementptr inbounds float, float addrspace(1)* %0, i64 %113
  %115 = bitcast float addrspace(1)* %114 to i32 addrspace(1)*
  %116 = load i32, i32 addrspace(1)* %115, align 4, !tbaa !5
  %117 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 %6
  %118 = bitcast float addrspace(3)* %117 to i32 addrspace(3)*
  store i32 %116, i32 addrspace(3)* %118, align 4, !tbaa !5
  %119 = add nsw i32 %111, %1
  %120 = sext i32 %119 to i64
  %121 = add nsw i64 %120, %7
  %122 = getelementptr inbounds float, float addrspace(1)* %0, i64 %121
  %123 = bitcast float addrspace(1)* %122 to i32 addrspace(1)*
  %124 = load i32, i32 addrspace(1)* %123, align 4, !tbaa !5
  %125 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 %6
  %126 = bitcast float addrspace(3)* %125 to i32 addrspace(3)*
  store i32 %124, i32 addrspace(3)* %126, align 4, !tbaa !5
  %127 = add nsw i32 %119, %1
  %128 = sext i32 %127 to i64
  %129 = add nsw i64 %128, %7
  %130 = getelementptr inbounds float, float addrspace(1)* %0, i64 %129
  %131 = bitcast float addrspace(1)* %130 to i32 addrspace(1)*
  %132 = load i32, i32 addrspace(1)* %131, align 4, !tbaa !5
  %133 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 %6
  %134 = bitcast float addrspace(3)* %133 to i32 addrspace(3)*
  store i32 %132, i32 addrspace(3)* %134, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %135 = icmp eq i32 %6, 0
  br i1 %135, label %142, label %136

136:                                              ; preds = %3
  %137 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %138 = load float, float addrspace(3)* %137, align 16, !tbaa !5
  %139 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 0), align 16, !tbaa !5
  %140 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %141 = fdiv contract float %138, %139
  store float %141, float addrspace(3)* %140, align 16, !tbaa !5
  br label %142

142:                                              ; preds = %136, %3
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %135, label %150, label %143

143:                                              ; preds = %142
  %144 = load float, float addrspace(3)* %21, align 4, !tbaa !5
  %145 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %146 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 0), align 16, !tbaa !5
  %147 = load float, float addrspace(3)* %145, align 4, !tbaa !5
  %148 = fmul contract float %146, %147
  %149 = fsub contract float %144, %148
  store float %149, float addrspace(3)* %21, align 4, !tbaa !5
  br label %150

150:                                              ; preds = %143, %142
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %151 = icmp ugt i32 %6, 1
  br i1 %151, label %152, label %163

152:                                              ; preds = %150
  %153 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %154 = load float, float addrspace(3)* %153, align 4, !tbaa !5
  %155 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %156 = load float, float addrspace(3)* %155, align 16, !tbaa !5
  %157 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 1), align 4, !tbaa !5
  %158 = fmul contract float %156, %157
  %159 = fsub contract float %154, %158
  store float %159, float addrspace(3)* %153, align 4, !tbaa !5
  %160 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 1), align 4, !tbaa !5
  %161 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %162 = fdiv contract float %159, %160
  store float %162, float addrspace(3)* %161, align 4, !tbaa !5
  br label %163

163:                                              ; preds = %152, %150
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %151, label %164, label %176

164:                                              ; preds = %163
  %165 = load float, float addrspace(3)* %29, align 4, !tbaa !5
  %166 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 0), align 16, !tbaa !5
  %167 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %168 = load float, float addrspace(3)* %167, align 4, !tbaa !5
  %169 = fmul contract float %166, %168
  %170 = fsub contract float %165, %169
  store float %170, float addrspace(3)* %29, align 4, !tbaa !5
  %171 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 1), align 4, !tbaa !5
  %172 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %173 = load float, float addrspace(3)* %172, align 4, !tbaa !5
  %174 = fmul contract float %171, %173
  %175 = fsub contract float %170, %174
  store float %175, float addrspace(3)* %29, align 4, !tbaa !5
  br label %176

176:                                              ; preds = %164, %163
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %177 = icmp ugt i32 %6, 2
  br i1 %177, label %178, label %194

178:                                              ; preds = %176
  %179 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %180 = load float, float addrspace(3)* %179, align 8, !tbaa !5
  %181 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %182 = load float, float addrspace(3)* %181, align 16, !tbaa !5
  %183 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 2), align 8, !tbaa !5
  %184 = fmul contract float %182, %183
  %185 = fsub contract float %180, %184
  store float %185, float addrspace(3)* %179, align 8, !tbaa !5
  %186 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %187 = load float, float addrspace(3)* %186, align 4, !tbaa !5
  %188 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 2), align 8, !tbaa !5
  %189 = fmul contract float %187, %188
  %190 = fsub contract float %185, %189
  store float %190, float addrspace(3)* %179, align 8, !tbaa !5
  %191 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 2), align 8, !tbaa !5
  %192 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %193 = fdiv contract float %190, %191
  store float %193, float addrspace(3)* %192, align 8, !tbaa !5
  br label %194

194:                                              ; preds = %178, %176
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %177, label %195, label %212

195:                                              ; preds = %194
  %196 = load float, float addrspace(3)* %37, align 4, !tbaa !5
  %197 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 0), align 16, !tbaa !5
  %198 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %199 = load float, float addrspace(3)* %198, align 4, !tbaa !5
  %200 = fmul contract float %197, %199
  %201 = fsub contract float %196, %200
  store float %201, float addrspace(3)* %37, align 4, !tbaa !5
  %202 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 1), align 4, !tbaa !5
  %203 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %204 = load float, float addrspace(3)* %203, align 4, !tbaa !5
  %205 = fmul contract float %202, %204
  %206 = fsub contract float %201, %205
  store float %206, float addrspace(3)* %37, align 4, !tbaa !5
  %207 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 2), align 8, !tbaa !5
  %208 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %209 = load float, float addrspace(3)* %208, align 4, !tbaa !5
  %210 = fmul contract float %207, %209
  %211 = fsub contract float %206, %210
  store float %211, float addrspace(3)* %37, align 4, !tbaa !5
  br label %212

212:                                              ; preds = %195, %194
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %213 = icmp ugt i32 %6, 3
  br i1 %213, label %214, label %235

214:                                              ; preds = %212
  %215 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %216 = load float, float addrspace(3)* %215, align 4, !tbaa !5
  %217 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %218 = load float, float addrspace(3)* %217, align 16, !tbaa !5
  %219 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 3), align 4, !tbaa !5
  %220 = fmul contract float %218, %219
  %221 = fsub contract float %216, %220
  store float %221, float addrspace(3)* %215, align 4, !tbaa !5
  %222 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %223 = load float, float addrspace(3)* %222, align 4, !tbaa !5
  %224 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 3), align 4, !tbaa !5
  %225 = fmul contract float %223, %224
  %226 = fsub contract float %221, %225
  store float %226, float addrspace(3)* %215, align 4, !tbaa !5
  %227 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %228 = load float, float addrspace(3)* %227, align 8, !tbaa !5
  %229 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 3), align 4, !tbaa !5
  %230 = fmul contract float %228, %229
  %231 = fsub contract float %226, %230
  store float %231, float addrspace(3)* %215, align 4, !tbaa !5
  %232 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 3), align 4, !tbaa !5
  %233 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %234 = fdiv contract float %231, %232
  store float %234, float addrspace(3)* %233, align 4, !tbaa !5
  br label %235

235:                                              ; preds = %214, %212
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %213, label %236, label %258

236:                                              ; preds = %235
  %237 = load float, float addrspace(3)* %45, align 4, !tbaa !5
  %238 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 0), align 16, !tbaa !5
  %239 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %240 = load float, float addrspace(3)* %239, align 4, !tbaa !5
  %241 = fmul contract float %238, %240
  %242 = fsub contract float %237, %241
  store float %242, float addrspace(3)* %45, align 4, !tbaa !5
  %243 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 1), align 4, !tbaa !5
  %244 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %245 = load float, float addrspace(3)* %244, align 4, !tbaa !5
  %246 = fmul contract float %243, %245
  %247 = fsub contract float %242, %246
  store float %247, float addrspace(3)* %45, align 4, !tbaa !5
  %248 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 2), align 8, !tbaa !5
  %249 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %250 = load float, float addrspace(3)* %249, align 4, !tbaa !5
  %251 = fmul contract float %248, %250
  %252 = fsub contract float %247, %251
  store float %252, float addrspace(3)* %45, align 4, !tbaa !5
  %253 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 3), align 4, !tbaa !5
  %254 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %255 = load float, float addrspace(3)* %254, align 4, !tbaa !5
  %256 = fmul contract float %253, %255
  %257 = fsub contract float %252, %256
  store float %257, float addrspace(3)* %45, align 4, !tbaa !5
  br label %258

258:                                              ; preds = %236, %235
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %259 = icmp ugt i32 %6, 4
  br i1 %259, label %260, label %286

260:                                              ; preds = %258
  %261 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %262 = load float, float addrspace(3)* %261, align 16, !tbaa !5
  %263 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %264 = load float, float addrspace(3)* %263, align 16, !tbaa !5
  %265 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 4), align 16, !tbaa !5
  %266 = fmul contract float %264, %265
  %267 = fsub contract float %262, %266
  store float %267, float addrspace(3)* %261, align 16, !tbaa !5
  %268 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %269 = load float, float addrspace(3)* %268, align 4, !tbaa !5
  %270 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 4), align 16, !tbaa !5
  %271 = fmul contract float %269, %270
  %272 = fsub contract float %267, %271
  store float %272, float addrspace(3)* %261, align 16, !tbaa !5
  %273 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %274 = load float, float addrspace(3)* %273, align 8, !tbaa !5
  %275 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 4), align 16, !tbaa !5
  %276 = fmul contract float %274, %275
  %277 = fsub contract float %272, %276
  store float %277, float addrspace(3)* %261, align 16, !tbaa !5
  %278 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %279 = load float, float addrspace(3)* %278, align 4, !tbaa !5
  %280 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 4), align 16, !tbaa !5
  %281 = fmul contract float %279, %280
  %282 = fsub contract float %277, %281
  store float %282, float addrspace(3)* %261, align 16, !tbaa !5
  %283 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 4), align 16, !tbaa !5
  %284 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %285 = fdiv contract float %282, %283
  store float %285, float addrspace(3)* %284, align 16, !tbaa !5
  br label %286

286:                                              ; preds = %260, %258
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %259, label %287, label %314

287:                                              ; preds = %286
  %288 = load float, float addrspace(3)* %53, align 4, !tbaa !5
  %289 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 0), align 16, !tbaa !5
  %290 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %291 = load float, float addrspace(3)* %290, align 4, !tbaa !5
  %292 = fmul contract float %289, %291
  %293 = fsub contract float %288, %292
  store float %293, float addrspace(3)* %53, align 4, !tbaa !5
  %294 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 1), align 4, !tbaa !5
  %295 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %296 = load float, float addrspace(3)* %295, align 4, !tbaa !5
  %297 = fmul contract float %294, %296
  %298 = fsub contract float %293, %297
  store float %298, float addrspace(3)* %53, align 4, !tbaa !5
  %299 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 2), align 8, !tbaa !5
  %300 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %301 = load float, float addrspace(3)* %300, align 4, !tbaa !5
  %302 = fmul contract float %299, %301
  %303 = fsub contract float %298, %302
  store float %303, float addrspace(3)* %53, align 4, !tbaa !5
  %304 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 3), align 4, !tbaa !5
  %305 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %306 = load float, float addrspace(3)* %305, align 4, !tbaa !5
  %307 = fmul contract float %304, %306
  %308 = fsub contract float %303, %307
  store float %308, float addrspace(3)* %53, align 4, !tbaa !5
  %309 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 4), align 16, !tbaa !5
  %310 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %311 = load float, float addrspace(3)* %310, align 4, !tbaa !5
  %312 = fmul contract float %309, %311
  %313 = fsub contract float %308, %312
  store float %313, float addrspace(3)* %53, align 4, !tbaa !5
  br label %314

314:                                              ; preds = %287, %286
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %315 = icmp ugt i32 %6, 5
  br i1 %315, label %316, label %347

316:                                              ; preds = %314
  %317 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %318 = load float, float addrspace(3)* %317, align 4, !tbaa !5
  %319 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %320 = load float, float addrspace(3)* %319, align 16, !tbaa !5
  %321 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 5), align 4, !tbaa !5
  %322 = fmul contract float %320, %321
  %323 = fsub contract float %318, %322
  store float %323, float addrspace(3)* %317, align 4, !tbaa !5
  %324 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %325 = load float, float addrspace(3)* %324, align 4, !tbaa !5
  %326 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 5), align 4, !tbaa !5
  %327 = fmul contract float %325, %326
  %328 = fsub contract float %323, %327
  store float %328, float addrspace(3)* %317, align 4, !tbaa !5
  %329 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %330 = load float, float addrspace(3)* %329, align 8, !tbaa !5
  %331 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 5), align 4, !tbaa !5
  %332 = fmul contract float %330, %331
  %333 = fsub contract float %328, %332
  store float %333, float addrspace(3)* %317, align 4, !tbaa !5
  %334 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %335 = load float, float addrspace(3)* %334, align 4, !tbaa !5
  %336 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 5), align 4, !tbaa !5
  %337 = fmul contract float %335, %336
  %338 = fsub contract float %333, %337
  store float %338, float addrspace(3)* %317, align 4, !tbaa !5
  %339 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %340 = load float, float addrspace(3)* %339, align 16, !tbaa !5
  %341 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 5), align 4, !tbaa !5
  %342 = fmul contract float %340, %341
  %343 = fsub contract float %338, %342
  store float %343, float addrspace(3)* %317, align 4, !tbaa !5
  %344 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 5), align 4, !tbaa !5
  %345 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %346 = fdiv contract float %343, %344
  store float %346, float addrspace(3)* %345, align 4, !tbaa !5
  br label %347

347:                                              ; preds = %316, %314
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %315, label %348, label %380

348:                                              ; preds = %347
  %349 = load float, float addrspace(3)* %61, align 4, !tbaa !5
  %350 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 0), align 16, !tbaa !5
  %351 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %352 = load float, float addrspace(3)* %351, align 4, !tbaa !5
  %353 = fmul contract float %350, %352
  %354 = fsub contract float %349, %353
  store float %354, float addrspace(3)* %61, align 4, !tbaa !5
  %355 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 1), align 4, !tbaa !5
  %356 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %357 = load float, float addrspace(3)* %356, align 4, !tbaa !5
  %358 = fmul contract float %355, %357
  %359 = fsub contract float %354, %358
  store float %359, float addrspace(3)* %61, align 4, !tbaa !5
  %360 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 2), align 8, !tbaa !5
  %361 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %362 = load float, float addrspace(3)* %361, align 4, !tbaa !5
  %363 = fmul contract float %360, %362
  %364 = fsub contract float %359, %363
  store float %364, float addrspace(3)* %61, align 4, !tbaa !5
  %365 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 3), align 4, !tbaa !5
  %366 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %367 = load float, float addrspace(3)* %366, align 4, !tbaa !5
  %368 = fmul contract float %365, %367
  %369 = fsub contract float %364, %368
  store float %369, float addrspace(3)* %61, align 4, !tbaa !5
  %370 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 4), align 16, !tbaa !5
  %371 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %372 = load float, float addrspace(3)* %371, align 4, !tbaa !5
  %373 = fmul contract float %370, %372
  %374 = fsub contract float %369, %373
  store float %374, float addrspace(3)* %61, align 4, !tbaa !5
  %375 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 5), align 4, !tbaa !5
  %376 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %377 = load float, float addrspace(3)* %376, align 4, !tbaa !5
  %378 = fmul contract float %375, %377
  %379 = fsub contract float %374, %378
  store float %379, float addrspace(3)* %61, align 4, !tbaa !5
  br label %380

380:                                              ; preds = %348, %347
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %381 = icmp ugt i32 %6, 6
  br i1 %381, label %382, label %418

382:                                              ; preds = %380
  %383 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %384 = load float, float addrspace(3)* %383, align 8, !tbaa !5
  %385 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %386 = load float, float addrspace(3)* %385, align 16, !tbaa !5
  %387 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 6), align 8, !tbaa !5
  %388 = fmul contract float %386, %387
  %389 = fsub contract float %384, %388
  store float %389, float addrspace(3)* %383, align 8, !tbaa !5
  %390 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %391 = load float, float addrspace(3)* %390, align 4, !tbaa !5
  %392 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 6), align 8, !tbaa !5
  %393 = fmul contract float %391, %392
  %394 = fsub contract float %389, %393
  store float %394, float addrspace(3)* %383, align 8, !tbaa !5
  %395 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %396 = load float, float addrspace(3)* %395, align 8, !tbaa !5
  %397 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 6), align 8, !tbaa !5
  %398 = fmul contract float %396, %397
  %399 = fsub contract float %394, %398
  store float %399, float addrspace(3)* %383, align 8, !tbaa !5
  %400 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %401 = load float, float addrspace(3)* %400, align 4, !tbaa !5
  %402 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 6), align 8, !tbaa !5
  %403 = fmul contract float %401, %402
  %404 = fsub contract float %399, %403
  store float %404, float addrspace(3)* %383, align 8, !tbaa !5
  %405 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %406 = load float, float addrspace(3)* %405, align 16, !tbaa !5
  %407 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 6), align 8, !tbaa !5
  %408 = fmul contract float %406, %407
  %409 = fsub contract float %404, %408
  store float %409, float addrspace(3)* %383, align 8, !tbaa !5
  %410 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %411 = load float, float addrspace(3)* %410, align 4, !tbaa !5
  %412 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 6), align 8, !tbaa !5
  %413 = fmul contract float %411, %412
  %414 = fsub contract float %409, %413
  store float %414, float addrspace(3)* %383, align 8, !tbaa !5
  %415 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 6), align 8, !tbaa !5
  %416 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %417 = fdiv contract float %414, %415
  store float %417, float addrspace(3)* %416, align 8, !tbaa !5
  br label %418

418:                                              ; preds = %382, %380
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %381, label %419, label %456

419:                                              ; preds = %418
  %420 = load float, float addrspace(3)* %69, align 4, !tbaa !5
  %421 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 0), align 16, !tbaa !5
  %422 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %423 = load float, float addrspace(3)* %422, align 4, !tbaa !5
  %424 = fmul contract float %421, %423
  %425 = fsub contract float %420, %424
  store float %425, float addrspace(3)* %69, align 4, !tbaa !5
  %426 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 1), align 4, !tbaa !5
  %427 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %428 = load float, float addrspace(3)* %427, align 4, !tbaa !5
  %429 = fmul contract float %426, %428
  %430 = fsub contract float %425, %429
  store float %430, float addrspace(3)* %69, align 4, !tbaa !5
  %431 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 2), align 8, !tbaa !5
  %432 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %433 = load float, float addrspace(3)* %432, align 4, !tbaa !5
  %434 = fmul contract float %431, %433
  %435 = fsub contract float %430, %434
  store float %435, float addrspace(3)* %69, align 4, !tbaa !5
  %436 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 3), align 4, !tbaa !5
  %437 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %438 = load float, float addrspace(3)* %437, align 4, !tbaa !5
  %439 = fmul contract float %436, %438
  %440 = fsub contract float %435, %439
  store float %440, float addrspace(3)* %69, align 4, !tbaa !5
  %441 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 4), align 16, !tbaa !5
  %442 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %443 = load float, float addrspace(3)* %442, align 4, !tbaa !5
  %444 = fmul contract float %441, %443
  %445 = fsub contract float %440, %444
  store float %445, float addrspace(3)* %69, align 4, !tbaa !5
  %446 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 5), align 4, !tbaa !5
  %447 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %448 = load float, float addrspace(3)* %447, align 4, !tbaa !5
  %449 = fmul contract float %446, %448
  %450 = fsub contract float %445, %449
  store float %450, float addrspace(3)* %69, align 4, !tbaa !5
  %451 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 6), align 8, !tbaa !5
  %452 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %453 = load float, float addrspace(3)* %452, align 4, !tbaa !5
  %454 = fmul contract float %451, %453
  %455 = fsub contract float %450, %454
  store float %455, float addrspace(3)* %69, align 4, !tbaa !5
  br label %456

456:                                              ; preds = %419, %418
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %457 = icmp ugt i32 %6, 7
  br i1 %457, label %458, label %499

458:                                              ; preds = %456
  %459 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %460 = load float, float addrspace(3)* %459, align 4, !tbaa !5
  %461 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %462 = load float, float addrspace(3)* %461, align 16, !tbaa !5
  %463 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 7), align 4, !tbaa !5
  %464 = fmul contract float %462, %463
  %465 = fsub contract float %460, %464
  store float %465, float addrspace(3)* %459, align 4, !tbaa !5
  %466 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %467 = load float, float addrspace(3)* %466, align 4, !tbaa !5
  %468 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 7), align 4, !tbaa !5
  %469 = fmul contract float %467, %468
  %470 = fsub contract float %465, %469
  store float %470, float addrspace(3)* %459, align 4, !tbaa !5
  %471 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %472 = load float, float addrspace(3)* %471, align 8, !tbaa !5
  %473 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 7), align 4, !tbaa !5
  %474 = fmul contract float %472, %473
  %475 = fsub contract float %470, %474
  store float %475, float addrspace(3)* %459, align 4, !tbaa !5
  %476 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %477 = load float, float addrspace(3)* %476, align 4, !tbaa !5
  %478 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 7), align 4, !tbaa !5
  %479 = fmul contract float %477, %478
  %480 = fsub contract float %475, %479
  store float %480, float addrspace(3)* %459, align 4, !tbaa !5
  %481 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %482 = load float, float addrspace(3)* %481, align 16, !tbaa !5
  %483 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 7), align 4, !tbaa !5
  %484 = fmul contract float %482, %483
  %485 = fsub contract float %480, %484
  store float %485, float addrspace(3)* %459, align 4, !tbaa !5
  %486 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %487 = load float, float addrspace(3)* %486, align 4, !tbaa !5
  %488 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 7), align 4, !tbaa !5
  %489 = fmul contract float %487, %488
  %490 = fsub contract float %485, %489
  store float %490, float addrspace(3)* %459, align 4, !tbaa !5
  %491 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %492 = load float, float addrspace(3)* %491, align 8, !tbaa !5
  %493 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 7), align 4, !tbaa !5
  %494 = fmul contract float %492, %493
  %495 = fsub contract float %490, %494
  store float %495, float addrspace(3)* %459, align 4, !tbaa !5
  %496 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 7), align 4, !tbaa !5
  %497 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %498 = fdiv contract float %495, %496
  store float %498, float addrspace(3)* %497, align 4, !tbaa !5
  br label %499

499:                                              ; preds = %458, %456
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %457, label %500, label %542

500:                                              ; preds = %499
  %501 = load float, float addrspace(3)* %77, align 4, !tbaa !5
  %502 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 0), align 16, !tbaa !5
  %503 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %504 = load float, float addrspace(3)* %503, align 4, !tbaa !5
  %505 = fmul contract float %502, %504
  %506 = fsub contract float %501, %505
  store float %506, float addrspace(3)* %77, align 4, !tbaa !5
  %507 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 1), align 4, !tbaa !5
  %508 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %509 = load float, float addrspace(3)* %508, align 4, !tbaa !5
  %510 = fmul contract float %507, %509
  %511 = fsub contract float %506, %510
  store float %511, float addrspace(3)* %77, align 4, !tbaa !5
  %512 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 2), align 8, !tbaa !5
  %513 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %514 = load float, float addrspace(3)* %513, align 4, !tbaa !5
  %515 = fmul contract float %512, %514
  %516 = fsub contract float %511, %515
  store float %516, float addrspace(3)* %77, align 4, !tbaa !5
  %517 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 3), align 4, !tbaa !5
  %518 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %519 = load float, float addrspace(3)* %518, align 4, !tbaa !5
  %520 = fmul contract float %517, %519
  %521 = fsub contract float %516, %520
  store float %521, float addrspace(3)* %77, align 4, !tbaa !5
  %522 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 4), align 16, !tbaa !5
  %523 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %524 = load float, float addrspace(3)* %523, align 4, !tbaa !5
  %525 = fmul contract float %522, %524
  %526 = fsub contract float %521, %525
  store float %526, float addrspace(3)* %77, align 4, !tbaa !5
  %527 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 5), align 4, !tbaa !5
  %528 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %529 = load float, float addrspace(3)* %528, align 4, !tbaa !5
  %530 = fmul contract float %527, %529
  %531 = fsub contract float %526, %530
  store float %531, float addrspace(3)* %77, align 4, !tbaa !5
  %532 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 6), align 8, !tbaa !5
  %533 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %534 = load float, float addrspace(3)* %533, align 4, !tbaa !5
  %535 = fmul contract float %532, %534
  %536 = fsub contract float %531, %535
  store float %536, float addrspace(3)* %77, align 4, !tbaa !5
  %537 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 7), align 4, !tbaa !5
  %538 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %539 = load float, float addrspace(3)* %538, align 4, !tbaa !5
  %540 = fmul contract float %537, %539
  %541 = fsub contract float %536, %540
  store float %541, float addrspace(3)* %77, align 4, !tbaa !5
  br label %542

542:                                              ; preds = %500, %499
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %543 = icmp ugt i32 %6, 8
  br i1 %543, label %544, label %590

544:                                              ; preds = %542
  %545 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %546 = load float, float addrspace(3)* %545, align 16, !tbaa !5
  %547 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %548 = load float, float addrspace(3)* %547, align 16, !tbaa !5
  %549 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 8), align 16, !tbaa !5
  %550 = fmul contract float %548, %549
  %551 = fsub contract float %546, %550
  store float %551, float addrspace(3)* %545, align 16, !tbaa !5
  %552 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %553 = load float, float addrspace(3)* %552, align 4, !tbaa !5
  %554 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 8), align 16, !tbaa !5
  %555 = fmul contract float %553, %554
  %556 = fsub contract float %551, %555
  store float %556, float addrspace(3)* %545, align 16, !tbaa !5
  %557 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %558 = load float, float addrspace(3)* %557, align 8, !tbaa !5
  %559 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 8), align 16, !tbaa !5
  %560 = fmul contract float %558, %559
  %561 = fsub contract float %556, %560
  store float %561, float addrspace(3)* %545, align 16, !tbaa !5
  %562 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %563 = load float, float addrspace(3)* %562, align 4, !tbaa !5
  %564 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 8), align 16, !tbaa !5
  %565 = fmul contract float %563, %564
  %566 = fsub contract float %561, %565
  store float %566, float addrspace(3)* %545, align 16, !tbaa !5
  %567 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %568 = load float, float addrspace(3)* %567, align 16, !tbaa !5
  %569 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 8), align 16, !tbaa !5
  %570 = fmul contract float %568, %569
  %571 = fsub contract float %566, %570
  store float %571, float addrspace(3)* %545, align 16, !tbaa !5
  %572 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %573 = load float, float addrspace(3)* %572, align 4, !tbaa !5
  %574 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 8), align 16, !tbaa !5
  %575 = fmul contract float %573, %574
  %576 = fsub contract float %571, %575
  store float %576, float addrspace(3)* %545, align 16, !tbaa !5
  %577 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %578 = load float, float addrspace(3)* %577, align 8, !tbaa !5
  %579 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 8), align 16, !tbaa !5
  %580 = fmul contract float %578, %579
  %581 = fsub contract float %576, %580
  store float %581, float addrspace(3)* %545, align 16, !tbaa !5
  %582 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %583 = load float, float addrspace(3)* %582, align 4, !tbaa !5
  %584 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 8), align 16, !tbaa !5
  %585 = fmul contract float %583, %584
  %586 = fsub contract float %581, %585
  store float %586, float addrspace(3)* %545, align 16, !tbaa !5
  %587 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 8), align 16, !tbaa !5
  %588 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %589 = fdiv contract float %586, %587
  store float %589, float addrspace(3)* %588, align 16, !tbaa !5
  br label %590

590:                                              ; preds = %544, %542
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %543, label %591, label %638

591:                                              ; preds = %590
  %592 = load float, float addrspace(3)* %85, align 4, !tbaa !5
  %593 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 0), align 16, !tbaa !5
  %594 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %595 = load float, float addrspace(3)* %594, align 4, !tbaa !5
  %596 = fmul contract float %593, %595
  %597 = fsub contract float %592, %596
  store float %597, float addrspace(3)* %85, align 4, !tbaa !5
  %598 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 1), align 4, !tbaa !5
  %599 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %600 = load float, float addrspace(3)* %599, align 4, !tbaa !5
  %601 = fmul contract float %598, %600
  %602 = fsub contract float %597, %601
  store float %602, float addrspace(3)* %85, align 4, !tbaa !5
  %603 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 2), align 8, !tbaa !5
  %604 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %605 = load float, float addrspace(3)* %604, align 4, !tbaa !5
  %606 = fmul contract float %603, %605
  %607 = fsub contract float %602, %606
  store float %607, float addrspace(3)* %85, align 4, !tbaa !5
  %608 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 3), align 4, !tbaa !5
  %609 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %610 = load float, float addrspace(3)* %609, align 4, !tbaa !5
  %611 = fmul contract float %608, %610
  %612 = fsub contract float %607, %611
  store float %612, float addrspace(3)* %85, align 4, !tbaa !5
  %613 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 4), align 16, !tbaa !5
  %614 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %615 = load float, float addrspace(3)* %614, align 4, !tbaa !5
  %616 = fmul contract float %613, %615
  %617 = fsub contract float %612, %616
  store float %617, float addrspace(3)* %85, align 4, !tbaa !5
  %618 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 5), align 4, !tbaa !5
  %619 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %620 = load float, float addrspace(3)* %619, align 4, !tbaa !5
  %621 = fmul contract float %618, %620
  %622 = fsub contract float %617, %621
  store float %622, float addrspace(3)* %85, align 4, !tbaa !5
  %623 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 6), align 8, !tbaa !5
  %624 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %625 = load float, float addrspace(3)* %624, align 4, !tbaa !5
  %626 = fmul contract float %623, %625
  %627 = fsub contract float %622, %626
  store float %627, float addrspace(3)* %85, align 4, !tbaa !5
  %628 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 7), align 4, !tbaa !5
  %629 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %630 = load float, float addrspace(3)* %629, align 4, !tbaa !5
  %631 = fmul contract float %628, %630
  %632 = fsub contract float %627, %631
  store float %632, float addrspace(3)* %85, align 4, !tbaa !5
  %633 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 8), align 16, !tbaa !5
  %634 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %635 = load float, float addrspace(3)* %634, align 4, !tbaa !5
  %636 = fmul contract float %633, %635
  %637 = fsub contract float %632, %636
  store float %637, float addrspace(3)* %85, align 4, !tbaa !5
  br label %638

638:                                              ; preds = %591, %590
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %639 = icmp ugt i32 %6, 9
  br i1 %639, label %640, label %691

640:                                              ; preds = %638
  %641 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 9
  %642 = load float, float addrspace(3)* %641, align 4, !tbaa !5
  %643 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %644 = load float, float addrspace(3)* %643, align 16, !tbaa !5
  %645 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 9), align 4, !tbaa !5
  %646 = fmul contract float %644, %645
  %647 = fsub contract float %642, %646
  store float %647, float addrspace(3)* %641, align 4, !tbaa !5
  %648 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %649 = load float, float addrspace(3)* %648, align 4, !tbaa !5
  %650 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 9), align 4, !tbaa !5
  %651 = fmul contract float %649, %650
  %652 = fsub contract float %647, %651
  store float %652, float addrspace(3)* %641, align 4, !tbaa !5
  %653 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %654 = load float, float addrspace(3)* %653, align 8, !tbaa !5
  %655 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 9), align 4, !tbaa !5
  %656 = fmul contract float %654, %655
  %657 = fsub contract float %652, %656
  store float %657, float addrspace(3)* %641, align 4, !tbaa !5
  %658 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %659 = load float, float addrspace(3)* %658, align 4, !tbaa !5
  %660 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 9), align 4, !tbaa !5
  %661 = fmul contract float %659, %660
  %662 = fsub contract float %657, %661
  store float %662, float addrspace(3)* %641, align 4, !tbaa !5
  %663 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %664 = load float, float addrspace(3)* %663, align 16, !tbaa !5
  %665 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 9), align 4, !tbaa !5
  %666 = fmul contract float %664, %665
  %667 = fsub contract float %662, %666
  store float %667, float addrspace(3)* %641, align 4, !tbaa !5
  %668 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %669 = load float, float addrspace(3)* %668, align 4, !tbaa !5
  %670 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 9), align 4, !tbaa !5
  %671 = fmul contract float %669, %670
  %672 = fsub contract float %667, %671
  store float %672, float addrspace(3)* %641, align 4, !tbaa !5
  %673 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %674 = load float, float addrspace(3)* %673, align 8, !tbaa !5
  %675 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 9), align 4, !tbaa !5
  %676 = fmul contract float %674, %675
  %677 = fsub contract float %672, %676
  store float %677, float addrspace(3)* %641, align 4, !tbaa !5
  %678 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %679 = load float, float addrspace(3)* %678, align 4, !tbaa !5
  %680 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 9), align 4, !tbaa !5
  %681 = fmul contract float %679, %680
  %682 = fsub contract float %677, %681
  store float %682, float addrspace(3)* %641, align 4, !tbaa !5
  %683 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %684 = load float, float addrspace(3)* %683, align 16, !tbaa !5
  %685 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 9), align 4, !tbaa !5
  %686 = fmul contract float %684, %685
  %687 = fsub contract float %682, %686
  store float %687, float addrspace(3)* %641, align 4, !tbaa !5
  %688 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 9), align 4, !tbaa !5
  %689 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 9
  %690 = fdiv contract float %687, %688
  store float %690, float addrspace(3)* %689, align 4, !tbaa !5
  br label %691

691:                                              ; preds = %640, %638
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %639, label %692, label %744

692:                                              ; preds = %691
  %693 = load float, float addrspace(3)* %93, align 4, !tbaa !5
  %694 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 0), align 16, !tbaa !5
  %695 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %696 = load float, float addrspace(3)* %695, align 4, !tbaa !5
  %697 = fmul contract float %694, %696
  %698 = fsub contract float %693, %697
  store float %698, float addrspace(3)* %93, align 4, !tbaa !5
  %699 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 1), align 4, !tbaa !5
  %700 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %701 = load float, float addrspace(3)* %700, align 4, !tbaa !5
  %702 = fmul contract float %699, %701
  %703 = fsub contract float %698, %702
  store float %703, float addrspace(3)* %93, align 4, !tbaa !5
  %704 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 2), align 8, !tbaa !5
  %705 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %706 = load float, float addrspace(3)* %705, align 4, !tbaa !5
  %707 = fmul contract float %704, %706
  %708 = fsub contract float %703, %707
  store float %708, float addrspace(3)* %93, align 4, !tbaa !5
  %709 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 3), align 4, !tbaa !5
  %710 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %711 = load float, float addrspace(3)* %710, align 4, !tbaa !5
  %712 = fmul contract float %709, %711
  %713 = fsub contract float %708, %712
  store float %713, float addrspace(3)* %93, align 4, !tbaa !5
  %714 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 4), align 16, !tbaa !5
  %715 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %716 = load float, float addrspace(3)* %715, align 4, !tbaa !5
  %717 = fmul contract float %714, %716
  %718 = fsub contract float %713, %717
  store float %718, float addrspace(3)* %93, align 4, !tbaa !5
  %719 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 5), align 4, !tbaa !5
  %720 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %721 = load float, float addrspace(3)* %720, align 4, !tbaa !5
  %722 = fmul contract float %719, %721
  %723 = fsub contract float %718, %722
  store float %723, float addrspace(3)* %93, align 4, !tbaa !5
  %724 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 6), align 8, !tbaa !5
  %725 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %726 = load float, float addrspace(3)* %725, align 4, !tbaa !5
  %727 = fmul contract float %724, %726
  %728 = fsub contract float %723, %727
  store float %728, float addrspace(3)* %93, align 4, !tbaa !5
  %729 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 7), align 4, !tbaa !5
  %730 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %731 = load float, float addrspace(3)* %730, align 4, !tbaa !5
  %732 = fmul contract float %729, %731
  %733 = fsub contract float %728, %732
  store float %733, float addrspace(3)* %93, align 4, !tbaa !5
  %734 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 8), align 16, !tbaa !5
  %735 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %736 = load float, float addrspace(3)* %735, align 4, !tbaa !5
  %737 = fmul contract float %734, %736
  %738 = fsub contract float %733, %737
  store float %738, float addrspace(3)* %93, align 4, !tbaa !5
  %739 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 9), align 4, !tbaa !5
  %740 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %741 = load float, float addrspace(3)* %740, align 4, !tbaa !5
  %742 = fmul contract float %739, %741
  %743 = fsub contract float %738, %742
  store float %743, float addrspace(3)* %93, align 4, !tbaa !5
  br label %744

744:                                              ; preds = %692, %691
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %745 = icmp ugt i32 %6, 10
  br i1 %745, label %746, label %802

746:                                              ; preds = %744
  %747 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 10
  %748 = load float, float addrspace(3)* %747, align 8, !tbaa !5
  %749 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %750 = load float, float addrspace(3)* %749, align 16, !tbaa !5
  %751 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 10), align 8, !tbaa !5
  %752 = fmul contract float %750, %751
  %753 = fsub contract float %748, %752
  store float %753, float addrspace(3)* %747, align 8, !tbaa !5
  %754 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %755 = load float, float addrspace(3)* %754, align 4, !tbaa !5
  %756 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 10), align 8, !tbaa !5
  %757 = fmul contract float %755, %756
  %758 = fsub contract float %753, %757
  store float %758, float addrspace(3)* %747, align 8, !tbaa !5
  %759 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %760 = load float, float addrspace(3)* %759, align 8, !tbaa !5
  %761 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 10), align 8, !tbaa !5
  %762 = fmul contract float %760, %761
  %763 = fsub contract float %758, %762
  store float %763, float addrspace(3)* %747, align 8, !tbaa !5
  %764 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %765 = load float, float addrspace(3)* %764, align 4, !tbaa !5
  %766 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 10), align 8, !tbaa !5
  %767 = fmul contract float %765, %766
  %768 = fsub contract float %763, %767
  store float %768, float addrspace(3)* %747, align 8, !tbaa !5
  %769 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %770 = load float, float addrspace(3)* %769, align 16, !tbaa !5
  %771 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 10), align 8, !tbaa !5
  %772 = fmul contract float %770, %771
  %773 = fsub contract float %768, %772
  store float %773, float addrspace(3)* %747, align 8, !tbaa !5
  %774 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %775 = load float, float addrspace(3)* %774, align 4, !tbaa !5
  %776 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 10), align 8, !tbaa !5
  %777 = fmul contract float %775, %776
  %778 = fsub contract float %773, %777
  store float %778, float addrspace(3)* %747, align 8, !tbaa !5
  %779 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %780 = load float, float addrspace(3)* %779, align 8, !tbaa !5
  %781 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 10), align 8, !tbaa !5
  %782 = fmul contract float %780, %781
  %783 = fsub contract float %778, %782
  store float %783, float addrspace(3)* %747, align 8, !tbaa !5
  %784 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %785 = load float, float addrspace(3)* %784, align 4, !tbaa !5
  %786 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 10), align 8, !tbaa !5
  %787 = fmul contract float %785, %786
  %788 = fsub contract float %783, %787
  store float %788, float addrspace(3)* %747, align 8, !tbaa !5
  %789 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %790 = load float, float addrspace(3)* %789, align 16, !tbaa !5
  %791 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 10), align 8, !tbaa !5
  %792 = fmul contract float %790, %791
  %793 = fsub contract float %788, %792
  store float %793, float addrspace(3)* %747, align 8, !tbaa !5
  %794 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 9
  %795 = load float, float addrspace(3)* %794, align 4, !tbaa !5
  %796 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 10), align 8, !tbaa !5
  %797 = fmul contract float %795, %796
  %798 = fsub contract float %793, %797
  store float %798, float addrspace(3)* %747, align 8, !tbaa !5
  %799 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 10), align 8, !tbaa !5
  %800 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 10
  %801 = fdiv contract float %798, %799
  store float %801, float addrspace(3)* %800, align 8, !tbaa !5
  br label %802

802:                                              ; preds = %746, %744
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %745, label %803, label %860

803:                                              ; preds = %802
  %804 = load float, float addrspace(3)* %101, align 4, !tbaa !5
  %805 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 0), align 16, !tbaa !5
  %806 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %807 = load float, float addrspace(3)* %806, align 4, !tbaa !5
  %808 = fmul contract float %805, %807
  %809 = fsub contract float %804, %808
  store float %809, float addrspace(3)* %101, align 4, !tbaa !5
  %810 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 1), align 4, !tbaa !5
  %811 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %812 = load float, float addrspace(3)* %811, align 4, !tbaa !5
  %813 = fmul contract float %810, %812
  %814 = fsub contract float %809, %813
  store float %814, float addrspace(3)* %101, align 4, !tbaa !5
  %815 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 2), align 8, !tbaa !5
  %816 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %817 = load float, float addrspace(3)* %816, align 4, !tbaa !5
  %818 = fmul contract float %815, %817
  %819 = fsub contract float %814, %818
  store float %819, float addrspace(3)* %101, align 4, !tbaa !5
  %820 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 3), align 4, !tbaa !5
  %821 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %822 = load float, float addrspace(3)* %821, align 4, !tbaa !5
  %823 = fmul contract float %820, %822
  %824 = fsub contract float %819, %823
  store float %824, float addrspace(3)* %101, align 4, !tbaa !5
  %825 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 4), align 16, !tbaa !5
  %826 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %827 = load float, float addrspace(3)* %826, align 4, !tbaa !5
  %828 = fmul contract float %825, %827
  %829 = fsub contract float %824, %828
  store float %829, float addrspace(3)* %101, align 4, !tbaa !5
  %830 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 5), align 4, !tbaa !5
  %831 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %832 = load float, float addrspace(3)* %831, align 4, !tbaa !5
  %833 = fmul contract float %830, %832
  %834 = fsub contract float %829, %833
  store float %834, float addrspace(3)* %101, align 4, !tbaa !5
  %835 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 6), align 8, !tbaa !5
  %836 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %837 = load float, float addrspace(3)* %836, align 4, !tbaa !5
  %838 = fmul contract float %835, %837
  %839 = fsub contract float %834, %838
  store float %839, float addrspace(3)* %101, align 4, !tbaa !5
  %840 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 7), align 4, !tbaa !5
  %841 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %842 = load float, float addrspace(3)* %841, align 4, !tbaa !5
  %843 = fmul contract float %840, %842
  %844 = fsub contract float %839, %843
  store float %844, float addrspace(3)* %101, align 4, !tbaa !5
  %845 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 8), align 16, !tbaa !5
  %846 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %847 = load float, float addrspace(3)* %846, align 4, !tbaa !5
  %848 = fmul contract float %845, %847
  %849 = fsub contract float %844, %848
  store float %849, float addrspace(3)* %101, align 4, !tbaa !5
  %850 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 9), align 4, !tbaa !5
  %851 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %852 = load float, float addrspace(3)* %851, align 4, !tbaa !5
  %853 = fmul contract float %850, %852
  %854 = fsub contract float %849, %853
  store float %854, float addrspace(3)* %101, align 4, !tbaa !5
  %855 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 10), align 8, !tbaa !5
  %856 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 %6
  %857 = load float, float addrspace(3)* %856, align 4, !tbaa !5
  %858 = fmul contract float %855, %857
  %859 = fsub contract float %854, %858
  store float %859, float addrspace(3)* %101, align 4, !tbaa !5
  br label %860

860:                                              ; preds = %803, %802
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %861 = icmp ugt i32 %6, 11
  br i1 %861, label %862, label %923

862:                                              ; preds = %860
  %863 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 11
  %864 = load float, float addrspace(3)* %863, align 4, !tbaa !5
  %865 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %866 = load float, float addrspace(3)* %865, align 16, !tbaa !5
  %867 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 11), align 4, !tbaa !5
  %868 = fmul contract float %866, %867
  %869 = fsub contract float %864, %868
  store float %869, float addrspace(3)* %863, align 4, !tbaa !5
  %870 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %871 = load float, float addrspace(3)* %870, align 4, !tbaa !5
  %872 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 11), align 4, !tbaa !5
  %873 = fmul contract float %871, %872
  %874 = fsub contract float %869, %873
  store float %874, float addrspace(3)* %863, align 4, !tbaa !5
  %875 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %876 = load float, float addrspace(3)* %875, align 8, !tbaa !5
  %877 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 11), align 4, !tbaa !5
  %878 = fmul contract float %876, %877
  %879 = fsub contract float %874, %878
  store float %879, float addrspace(3)* %863, align 4, !tbaa !5
  %880 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %881 = load float, float addrspace(3)* %880, align 4, !tbaa !5
  %882 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 11), align 4, !tbaa !5
  %883 = fmul contract float %881, %882
  %884 = fsub contract float %879, %883
  store float %884, float addrspace(3)* %863, align 4, !tbaa !5
  %885 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %886 = load float, float addrspace(3)* %885, align 16, !tbaa !5
  %887 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 11), align 4, !tbaa !5
  %888 = fmul contract float %886, %887
  %889 = fsub contract float %884, %888
  store float %889, float addrspace(3)* %863, align 4, !tbaa !5
  %890 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %891 = load float, float addrspace(3)* %890, align 4, !tbaa !5
  %892 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 11), align 4, !tbaa !5
  %893 = fmul contract float %891, %892
  %894 = fsub contract float %889, %893
  store float %894, float addrspace(3)* %863, align 4, !tbaa !5
  %895 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %896 = load float, float addrspace(3)* %895, align 8, !tbaa !5
  %897 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 11), align 4, !tbaa !5
  %898 = fmul contract float %896, %897
  %899 = fsub contract float %894, %898
  store float %899, float addrspace(3)* %863, align 4, !tbaa !5
  %900 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %901 = load float, float addrspace(3)* %900, align 4, !tbaa !5
  %902 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 11), align 4, !tbaa !5
  %903 = fmul contract float %901, %902
  %904 = fsub contract float %899, %903
  store float %904, float addrspace(3)* %863, align 4, !tbaa !5
  %905 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %906 = load float, float addrspace(3)* %905, align 16, !tbaa !5
  %907 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 11), align 4, !tbaa !5
  %908 = fmul contract float %906, %907
  %909 = fsub contract float %904, %908
  store float %909, float addrspace(3)* %863, align 4, !tbaa !5
  %910 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 9
  %911 = load float, float addrspace(3)* %910, align 4, !tbaa !5
  %912 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 11), align 4, !tbaa !5
  %913 = fmul contract float %911, %912
  %914 = fsub contract float %909, %913
  store float %914, float addrspace(3)* %863, align 4, !tbaa !5
  %915 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 10
  %916 = load float, float addrspace(3)* %915, align 8, !tbaa !5
  %917 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 11), align 4, !tbaa !5
  %918 = fmul contract float %916, %917
  %919 = fsub contract float %914, %918
  store float %919, float addrspace(3)* %863, align 4, !tbaa !5
  %920 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 11), align 4, !tbaa !5
  %921 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 11
  %922 = fdiv contract float %919, %920
  store float %922, float addrspace(3)* %921, align 4, !tbaa !5
  br label %923

923:                                              ; preds = %862, %860
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %861, label %924, label %986

924:                                              ; preds = %923
  %925 = load float, float addrspace(3)* %109, align 4, !tbaa !5
  %926 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 0), align 16, !tbaa !5
  %927 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %928 = load float, float addrspace(3)* %927, align 4, !tbaa !5
  %929 = fmul contract float %926, %928
  %930 = fsub contract float %925, %929
  store float %930, float addrspace(3)* %109, align 4, !tbaa !5
  %931 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 1), align 4, !tbaa !5
  %932 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %933 = load float, float addrspace(3)* %932, align 4, !tbaa !5
  %934 = fmul contract float %931, %933
  %935 = fsub contract float %930, %934
  store float %935, float addrspace(3)* %109, align 4, !tbaa !5
  %936 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 2), align 8, !tbaa !5
  %937 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %938 = load float, float addrspace(3)* %937, align 4, !tbaa !5
  %939 = fmul contract float %936, %938
  %940 = fsub contract float %935, %939
  store float %940, float addrspace(3)* %109, align 4, !tbaa !5
  %941 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 3), align 4, !tbaa !5
  %942 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %943 = load float, float addrspace(3)* %942, align 4, !tbaa !5
  %944 = fmul contract float %941, %943
  %945 = fsub contract float %940, %944
  store float %945, float addrspace(3)* %109, align 4, !tbaa !5
  %946 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 4), align 16, !tbaa !5
  %947 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %948 = load float, float addrspace(3)* %947, align 4, !tbaa !5
  %949 = fmul contract float %946, %948
  %950 = fsub contract float %945, %949
  store float %950, float addrspace(3)* %109, align 4, !tbaa !5
  %951 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 5), align 4, !tbaa !5
  %952 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %953 = load float, float addrspace(3)* %952, align 4, !tbaa !5
  %954 = fmul contract float %951, %953
  %955 = fsub contract float %950, %954
  store float %955, float addrspace(3)* %109, align 4, !tbaa !5
  %956 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 6), align 8, !tbaa !5
  %957 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %958 = load float, float addrspace(3)* %957, align 4, !tbaa !5
  %959 = fmul contract float %956, %958
  %960 = fsub contract float %955, %959
  store float %960, float addrspace(3)* %109, align 4, !tbaa !5
  %961 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 7), align 4, !tbaa !5
  %962 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %963 = load float, float addrspace(3)* %962, align 4, !tbaa !5
  %964 = fmul contract float %961, %963
  %965 = fsub contract float %960, %964
  store float %965, float addrspace(3)* %109, align 4, !tbaa !5
  %966 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 8), align 16, !tbaa !5
  %967 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %968 = load float, float addrspace(3)* %967, align 4, !tbaa !5
  %969 = fmul contract float %966, %968
  %970 = fsub contract float %965, %969
  store float %970, float addrspace(3)* %109, align 4, !tbaa !5
  %971 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 9), align 4, !tbaa !5
  %972 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %973 = load float, float addrspace(3)* %972, align 4, !tbaa !5
  %974 = fmul contract float %971, %973
  %975 = fsub contract float %970, %974
  store float %975, float addrspace(3)* %109, align 4, !tbaa !5
  %976 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 10), align 8, !tbaa !5
  %977 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 %6
  %978 = load float, float addrspace(3)* %977, align 4, !tbaa !5
  %979 = fmul contract float %976, %978
  %980 = fsub contract float %975, %979
  store float %980, float addrspace(3)* %109, align 4, !tbaa !5
  %981 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 11), align 4, !tbaa !5
  %982 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 %6
  %983 = load float, float addrspace(3)* %982, align 4, !tbaa !5
  %984 = fmul contract float %981, %983
  %985 = fsub contract float %980, %984
  store float %985, float addrspace(3)* %109, align 4, !tbaa !5
  br label %986

986:                                              ; preds = %924, %923
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %987 = icmp ugt i32 %6, 12
  br i1 %987, label %988, label %1054

988:                                              ; preds = %986
  %989 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 12
  %990 = load float, float addrspace(3)* %989, align 16, !tbaa !5
  %991 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %992 = load float, float addrspace(3)* %991, align 16, !tbaa !5
  %993 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 12), align 16, !tbaa !5
  %994 = fmul contract float %992, %993
  %995 = fsub contract float %990, %994
  store float %995, float addrspace(3)* %989, align 16, !tbaa !5
  %996 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %997 = load float, float addrspace(3)* %996, align 4, !tbaa !5
  %998 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 12), align 16, !tbaa !5
  %999 = fmul contract float %997, %998
  %1000 = fsub contract float %995, %999
  store float %1000, float addrspace(3)* %989, align 16, !tbaa !5
  %1001 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %1002 = load float, float addrspace(3)* %1001, align 8, !tbaa !5
  %1003 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 12), align 16, !tbaa !5
  %1004 = fmul contract float %1002, %1003
  %1005 = fsub contract float %1000, %1004
  store float %1005, float addrspace(3)* %989, align 16, !tbaa !5
  %1006 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %1007 = load float, float addrspace(3)* %1006, align 4, !tbaa !5
  %1008 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 12), align 16, !tbaa !5
  %1009 = fmul contract float %1007, %1008
  %1010 = fsub contract float %1005, %1009
  store float %1010, float addrspace(3)* %989, align 16, !tbaa !5
  %1011 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %1012 = load float, float addrspace(3)* %1011, align 16, !tbaa !5
  %1013 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 12), align 16, !tbaa !5
  %1014 = fmul contract float %1012, %1013
  %1015 = fsub contract float %1010, %1014
  store float %1015, float addrspace(3)* %989, align 16, !tbaa !5
  %1016 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %1017 = load float, float addrspace(3)* %1016, align 4, !tbaa !5
  %1018 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 12), align 16, !tbaa !5
  %1019 = fmul contract float %1017, %1018
  %1020 = fsub contract float %1015, %1019
  store float %1020, float addrspace(3)* %989, align 16, !tbaa !5
  %1021 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %1022 = load float, float addrspace(3)* %1021, align 8, !tbaa !5
  %1023 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 12), align 16, !tbaa !5
  %1024 = fmul contract float %1022, %1023
  %1025 = fsub contract float %1020, %1024
  store float %1025, float addrspace(3)* %989, align 16, !tbaa !5
  %1026 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %1027 = load float, float addrspace(3)* %1026, align 4, !tbaa !5
  %1028 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 12), align 16, !tbaa !5
  %1029 = fmul contract float %1027, %1028
  %1030 = fsub contract float %1025, %1029
  store float %1030, float addrspace(3)* %989, align 16, !tbaa !5
  %1031 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %1032 = load float, float addrspace(3)* %1031, align 16, !tbaa !5
  %1033 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 12), align 16, !tbaa !5
  %1034 = fmul contract float %1032, %1033
  %1035 = fsub contract float %1030, %1034
  store float %1035, float addrspace(3)* %989, align 16, !tbaa !5
  %1036 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 9
  %1037 = load float, float addrspace(3)* %1036, align 4, !tbaa !5
  %1038 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 12), align 16, !tbaa !5
  %1039 = fmul contract float %1037, %1038
  %1040 = fsub contract float %1035, %1039
  store float %1040, float addrspace(3)* %989, align 16, !tbaa !5
  %1041 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 10
  %1042 = load float, float addrspace(3)* %1041, align 8, !tbaa !5
  %1043 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 12), align 16, !tbaa !5
  %1044 = fmul contract float %1042, %1043
  %1045 = fsub contract float %1040, %1044
  store float %1045, float addrspace(3)* %989, align 16, !tbaa !5
  %1046 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 11
  %1047 = load float, float addrspace(3)* %1046, align 4, !tbaa !5
  %1048 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 12), align 16, !tbaa !5
  %1049 = fmul contract float %1047, %1048
  %1050 = fsub contract float %1045, %1049
  store float %1050, float addrspace(3)* %989, align 16, !tbaa !5
  %1051 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 12), align 16, !tbaa !5
  %1052 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 12
  %1053 = fdiv contract float %1050, %1051
  store float %1053, float addrspace(3)* %1052, align 16, !tbaa !5
  br label %1054

1054:                                             ; preds = %988, %986
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %987, label %1055, label %1122

1055:                                             ; preds = %1054
  %1056 = load float, float addrspace(3)* %117, align 4, !tbaa !5
  %1057 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 0), align 16, !tbaa !5
  %1058 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %1059 = load float, float addrspace(3)* %1058, align 4, !tbaa !5
  %1060 = fmul contract float %1057, %1059
  %1061 = fsub contract float %1056, %1060
  store float %1061, float addrspace(3)* %117, align 4, !tbaa !5
  %1062 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 1), align 4, !tbaa !5
  %1063 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %1064 = load float, float addrspace(3)* %1063, align 4, !tbaa !5
  %1065 = fmul contract float %1062, %1064
  %1066 = fsub contract float %1061, %1065
  store float %1066, float addrspace(3)* %117, align 4, !tbaa !5
  %1067 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 2), align 8, !tbaa !5
  %1068 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %1069 = load float, float addrspace(3)* %1068, align 4, !tbaa !5
  %1070 = fmul contract float %1067, %1069
  %1071 = fsub contract float %1066, %1070
  store float %1071, float addrspace(3)* %117, align 4, !tbaa !5
  %1072 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 3), align 4, !tbaa !5
  %1073 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %1074 = load float, float addrspace(3)* %1073, align 4, !tbaa !5
  %1075 = fmul contract float %1072, %1074
  %1076 = fsub contract float %1071, %1075
  store float %1076, float addrspace(3)* %117, align 4, !tbaa !5
  %1077 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 4), align 16, !tbaa !5
  %1078 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %1079 = load float, float addrspace(3)* %1078, align 4, !tbaa !5
  %1080 = fmul contract float %1077, %1079
  %1081 = fsub contract float %1076, %1080
  store float %1081, float addrspace(3)* %117, align 4, !tbaa !5
  %1082 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 5), align 4, !tbaa !5
  %1083 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %1084 = load float, float addrspace(3)* %1083, align 4, !tbaa !5
  %1085 = fmul contract float %1082, %1084
  %1086 = fsub contract float %1081, %1085
  store float %1086, float addrspace(3)* %117, align 4, !tbaa !5
  %1087 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 6), align 8, !tbaa !5
  %1088 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %1089 = load float, float addrspace(3)* %1088, align 4, !tbaa !5
  %1090 = fmul contract float %1087, %1089
  %1091 = fsub contract float %1086, %1090
  store float %1091, float addrspace(3)* %117, align 4, !tbaa !5
  %1092 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 7), align 4, !tbaa !5
  %1093 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %1094 = load float, float addrspace(3)* %1093, align 4, !tbaa !5
  %1095 = fmul contract float %1092, %1094
  %1096 = fsub contract float %1091, %1095
  store float %1096, float addrspace(3)* %117, align 4, !tbaa !5
  %1097 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 8), align 16, !tbaa !5
  %1098 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %1099 = load float, float addrspace(3)* %1098, align 4, !tbaa !5
  %1100 = fmul contract float %1097, %1099
  %1101 = fsub contract float %1096, %1100
  store float %1101, float addrspace(3)* %117, align 4, !tbaa !5
  %1102 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 9), align 4, !tbaa !5
  %1103 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %1104 = load float, float addrspace(3)* %1103, align 4, !tbaa !5
  %1105 = fmul contract float %1102, %1104
  %1106 = fsub contract float %1101, %1105
  store float %1106, float addrspace(3)* %117, align 4, !tbaa !5
  %1107 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 10), align 8, !tbaa !5
  %1108 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 %6
  %1109 = load float, float addrspace(3)* %1108, align 4, !tbaa !5
  %1110 = fmul contract float %1107, %1109
  %1111 = fsub contract float %1106, %1110
  store float %1111, float addrspace(3)* %117, align 4, !tbaa !5
  %1112 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 11), align 4, !tbaa !5
  %1113 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 %6
  %1114 = load float, float addrspace(3)* %1113, align 4, !tbaa !5
  %1115 = fmul contract float %1112, %1114
  %1116 = fsub contract float %1111, %1115
  store float %1116, float addrspace(3)* %117, align 4, !tbaa !5
  %1117 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 12), align 16, !tbaa !5
  %1118 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 %6
  %1119 = load float, float addrspace(3)* %1118, align 4, !tbaa !5
  %1120 = fmul contract float %1117, %1119
  %1121 = fsub contract float %1116, %1120
  store float %1121, float addrspace(3)* %117, align 4, !tbaa !5
  br label %1122

1122:                                             ; preds = %1055, %1054
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %1123 = icmp ugt i32 %6, 13
  br i1 %1123, label %1124, label %1195

1124:                                             ; preds = %1122
  %1125 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 13
  %1126 = load float, float addrspace(3)* %1125, align 4, !tbaa !5
  %1127 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %1128 = load float, float addrspace(3)* %1127, align 16, !tbaa !5
  %1129 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 13), align 4, !tbaa !5
  %1130 = fmul contract float %1128, %1129
  %1131 = fsub contract float %1126, %1130
  store float %1131, float addrspace(3)* %1125, align 4, !tbaa !5
  %1132 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %1133 = load float, float addrspace(3)* %1132, align 4, !tbaa !5
  %1134 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 13), align 4, !tbaa !5
  %1135 = fmul contract float %1133, %1134
  %1136 = fsub contract float %1131, %1135
  store float %1136, float addrspace(3)* %1125, align 4, !tbaa !5
  %1137 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %1138 = load float, float addrspace(3)* %1137, align 8, !tbaa !5
  %1139 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 13), align 4, !tbaa !5
  %1140 = fmul contract float %1138, %1139
  %1141 = fsub contract float %1136, %1140
  store float %1141, float addrspace(3)* %1125, align 4, !tbaa !5
  %1142 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %1143 = load float, float addrspace(3)* %1142, align 4, !tbaa !5
  %1144 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 13), align 4, !tbaa !5
  %1145 = fmul contract float %1143, %1144
  %1146 = fsub contract float %1141, %1145
  store float %1146, float addrspace(3)* %1125, align 4, !tbaa !5
  %1147 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %1148 = load float, float addrspace(3)* %1147, align 16, !tbaa !5
  %1149 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 13), align 4, !tbaa !5
  %1150 = fmul contract float %1148, %1149
  %1151 = fsub contract float %1146, %1150
  store float %1151, float addrspace(3)* %1125, align 4, !tbaa !5
  %1152 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %1153 = load float, float addrspace(3)* %1152, align 4, !tbaa !5
  %1154 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 13), align 4, !tbaa !5
  %1155 = fmul contract float %1153, %1154
  %1156 = fsub contract float %1151, %1155
  store float %1156, float addrspace(3)* %1125, align 4, !tbaa !5
  %1157 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %1158 = load float, float addrspace(3)* %1157, align 8, !tbaa !5
  %1159 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 13), align 4, !tbaa !5
  %1160 = fmul contract float %1158, %1159
  %1161 = fsub contract float %1156, %1160
  store float %1161, float addrspace(3)* %1125, align 4, !tbaa !5
  %1162 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %1163 = load float, float addrspace(3)* %1162, align 4, !tbaa !5
  %1164 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 13), align 4, !tbaa !5
  %1165 = fmul contract float %1163, %1164
  %1166 = fsub contract float %1161, %1165
  store float %1166, float addrspace(3)* %1125, align 4, !tbaa !5
  %1167 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %1168 = load float, float addrspace(3)* %1167, align 16, !tbaa !5
  %1169 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 13), align 4, !tbaa !5
  %1170 = fmul contract float %1168, %1169
  %1171 = fsub contract float %1166, %1170
  store float %1171, float addrspace(3)* %1125, align 4, !tbaa !5
  %1172 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 9
  %1173 = load float, float addrspace(3)* %1172, align 4, !tbaa !5
  %1174 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 13), align 4, !tbaa !5
  %1175 = fmul contract float %1173, %1174
  %1176 = fsub contract float %1171, %1175
  store float %1176, float addrspace(3)* %1125, align 4, !tbaa !5
  %1177 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 10
  %1178 = load float, float addrspace(3)* %1177, align 8, !tbaa !5
  %1179 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 13), align 4, !tbaa !5
  %1180 = fmul contract float %1178, %1179
  %1181 = fsub contract float %1176, %1180
  store float %1181, float addrspace(3)* %1125, align 4, !tbaa !5
  %1182 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 11
  %1183 = load float, float addrspace(3)* %1182, align 4, !tbaa !5
  %1184 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 13), align 4, !tbaa !5
  %1185 = fmul contract float %1183, %1184
  %1186 = fsub contract float %1181, %1185
  store float %1186, float addrspace(3)* %1125, align 4, !tbaa !5
  %1187 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 12
  %1188 = load float, float addrspace(3)* %1187, align 16, !tbaa !5
  %1189 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 13), align 4, !tbaa !5
  %1190 = fmul contract float %1188, %1189
  %1191 = fsub contract float %1186, %1190
  store float %1191, float addrspace(3)* %1125, align 4, !tbaa !5
  %1192 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 13), align 4, !tbaa !5
  %1193 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 13
  %1194 = fdiv contract float %1191, %1192
  store float %1194, float addrspace(3)* %1193, align 4, !tbaa !5
  br label %1195

1195:                                             ; preds = %1124, %1122
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %1123, label %1196, label %1268

1196:                                             ; preds = %1195
  %1197 = load float, float addrspace(3)* %125, align 4, !tbaa !5
  %1198 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 0), align 16, !tbaa !5
  %1199 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %1200 = load float, float addrspace(3)* %1199, align 4, !tbaa !5
  %1201 = fmul contract float %1198, %1200
  %1202 = fsub contract float %1197, %1201
  store float %1202, float addrspace(3)* %125, align 4, !tbaa !5
  %1203 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 1), align 4, !tbaa !5
  %1204 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %1205 = load float, float addrspace(3)* %1204, align 4, !tbaa !5
  %1206 = fmul contract float %1203, %1205
  %1207 = fsub contract float %1202, %1206
  store float %1207, float addrspace(3)* %125, align 4, !tbaa !5
  %1208 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 2), align 8, !tbaa !5
  %1209 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %1210 = load float, float addrspace(3)* %1209, align 4, !tbaa !5
  %1211 = fmul contract float %1208, %1210
  %1212 = fsub contract float %1207, %1211
  store float %1212, float addrspace(3)* %125, align 4, !tbaa !5
  %1213 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 3), align 4, !tbaa !5
  %1214 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %1215 = load float, float addrspace(3)* %1214, align 4, !tbaa !5
  %1216 = fmul contract float %1213, %1215
  %1217 = fsub contract float %1212, %1216
  store float %1217, float addrspace(3)* %125, align 4, !tbaa !5
  %1218 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 4), align 16, !tbaa !5
  %1219 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %1220 = load float, float addrspace(3)* %1219, align 4, !tbaa !5
  %1221 = fmul contract float %1218, %1220
  %1222 = fsub contract float %1217, %1221
  store float %1222, float addrspace(3)* %125, align 4, !tbaa !5
  %1223 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 5), align 4, !tbaa !5
  %1224 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %1225 = load float, float addrspace(3)* %1224, align 4, !tbaa !5
  %1226 = fmul contract float %1223, %1225
  %1227 = fsub contract float %1222, %1226
  store float %1227, float addrspace(3)* %125, align 4, !tbaa !5
  %1228 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 6), align 8, !tbaa !5
  %1229 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %1230 = load float, float addrspace(3)* %1229, align 4, !tbaa !5
  %1231 = fmul contract float %1228, %1230
  %1232 = fsub contract float %1227, %1231
  store float %1232, float addrspace(3)* %125, align 4, !tbaa !5
  %1233 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 7), align 4, !tbaa !5
  %1234 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %1235 = load float, float addrspace(3)* %1234, align 4, !tbaa !5
  %1236 = fmul contract float %1233, %1235
  %1237 = fsub contract float %1232, %1236
  store float %1237, float addrspace(3)* %125, align 4, !tbaa !5
  %1238 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 8), align 16, !tbaa !5
  %1239 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %1240 = load float, float addrspace(3)* %1239, align 4, !tbaa !5
  %1241 = fmul contract float %1238, %1240
  %1242 = fsub contract float %1237, %1241
  store float %1242, float addrspace(3)* %125, align 4, !tbaa !5
  %1243 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 9), align 4, !tbaa !5
  %1244 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %1245 = load float, float addrspace(3)* %1244, align 4, !tbaa !5
  %1246 = fmul contract float %1243, %1245
  %1247 = fsub contract float %1242, %1246
  store float %1247, float addrspace(3)* %125, align 4, !tbaa !5
  %1248 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 10), align 8, !tbaa !5
  %1249 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 %6
  %1250 = load float, float addrspace(3)* %1249, align 4, !tbaa !5
  %1251 = fmul contract float %1248, %1250
  %1252 = fsub contract float %1247, %1251
  store float %1252, float addrspace(3)* %125, align 4, !tbaa !5
  %1253 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 11), align 4, !tbaa !5
  %1254 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 %6
  %1255 = load float, float addrspace(3)* %1254, align 4, !tbaa !5
  %1256 = fmul contract float %1253, %1255
  %1257 = fsub contract float %1252, %1256
  store float %1257, float addrspace(3)* %125, align 4, !tbaa !5
  %1258 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 12), align 16, !tbaa !5
  %1259 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 %6
  %1260 = load float, float addrspace(3)* %1259, align 4, !tbaa !5
  %1261 = fmul contract float %1258, %1260
  %1262 = fsub contract float %1257, %1261
  store float %1262, float addrspace(3)* %125, align 4, !tbaa !5
  %1263 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 13), align 4, !tbaa !5
  %1264 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 %6
  %1265 = load float, float addrspace(3)* %1264, align 4, !tbaa !5
  %1266 = fmul contract float %1263, %1265
  %1267 = fsub contract float %1262, %1266
  store float %1267, float addrspace(3)* %125, align 4, !tbaa !5
  br label %1268

1268:                                             ; preds = %1196, %1195
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %1269 = icmp ugt i32 %6, 14
  br i1 %1269, label %1270, label %1346

1270:                                             ; preds = %1268
  %1271 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 14
  %1272 = load float, float addrspace(3)* %1271, align 8, !tbaa !5
  %1273 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  %1274 = load float, float addrspace(3)* %1273, align 16, !tbaa !5
  %1275 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 14), align 8, !tbaa !5
  %1276 = fmul contract float %1274, %1275
  %1277 = fsub contract float %1272, %1276
  store float %1277, float addrspace(3)* %1271, align 8, !tbaa !5
  %1278 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 1
  %1279 = load float, float addrspace(3)* %1278, align 4, !tbaa !5
  %1280 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 14), align 8, !tbaa !5
  %1281 = fmul contract float %1279, %1280
  %1282 = fsub contract float %1277, %1281
  store float %1282, float addrspace(3)* %1271, align 8, !tbaa !5
  %1283 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 2
  %1284 = load float, float addrspace(3)* %1283, align 8, !tbaa !5
  %1285 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 14), align 8, !tbaa !5
  %1286 = fmul contract float %1284, %1285
  %1287 = fsub contract float %1282, %1286
  store float %1287, float addrspace(3)* %1271, align 8, !tbaa !5
  %1288 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 3
  %1289 = load float, float addrspace(3)* %1288, align 4, !tbaa !5
  %1290 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 14), align 8, !tbaa !5
  %1291 = fmul contract float %1289, %1290
  %1292 = fsub contract float %1287, %1291
  store float %1292, float addrspace(3)* %1271, align 8, !tbaa !5
  %1293 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 4
  %1294 = load float, float addrspace(3)* %1293, align 16, !tbaa !5
  %1295 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 14), align 8, !tbaa !5
  %1296 = fmul contract float %1294, %1295
  %1297 = fsub contract float %1292, %1296
  store float %1297, float addrspace(3)* %1271, align 8, !tbaa !5
  %1298 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 5
  %1299 = load float, float addrspace(3)* %1298, align 4, !tbaa !5
  %1300 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 14), align 8, !tbaa !5
  %1301 = fmul contract float %1299, %1300
  %1302 = fsub contract float %1297, %1301
  store float %1302, float addrspace(3)* %1271, align 8, !tbaa !5
  %1303 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 6
  %1304 = load float, float addrspace(3)* %1303, align 8, !tbaa !5
  %1305 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 14), align 8, !tbaa !5
  %1306 = fmul contract float %1304, %1305
  %1307 = fsub contract float %1302, %1306
  store float %1307, float addrspace(3)* %1271, align 8, !tbaa !5
  %1308 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 7
  %1309 = load float, float addrspace(3)* %1308, align 4, !tbaa !5
  %1310 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 14), align 8, !tbaa !5
  %1311 = fmul contract float %1309, %1310
  %1312 = fsub contract float %1307, %1311
  store float %1312, float addrspace(3)* %1271, align 8, !tbaa !5
  %1313 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 8
  %1314 = load float, float addrspace(3)* %1313, align 16, !tbaa !5
  %1315 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 14), align 8, !tbaa !5
  %1316 = fmul contract float %1314, %1315
  %1317 = fsub contract float %1312, %1316
  store float %1317, float addrspace(3)* %1271, align 8, !tbaa !5
  %1318 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 9
  %1319 = load float, float addrspace(3)* %1318, align 4, !tbaa !5
  %1320 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 14), align 8, !tbaa !5
  %1321 = fmul contract float %1319, %1320
  %1322 = fsub contract float %1317, %1321
  store float %1322, float addrspace(3)* %1271, align 8, !tbaa !5
  %1323 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 10
  %1324 = load float, float addrspace(3)* %1323, align 8, !tbaa !5
  %1325 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 14), align 8, !tbaa !5
  %1326 = fmul contract float %1324, %1325
  %1327 = fsub contract float %1322, %1326
  store float %1327, float addrspace(3)* %1271, align 8, !tbaa !5
  %1328 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 11
  %1329 = load float, float addrspace(3)* %1328, align 4, !tbaa !5
  %1330 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 14), align 8, !tbaa !5
  %1331 = fmul contract float %1329, %1330
  %1332 = fsub contract float %1327, %1331
  store float %1332, float addrspace(3)* %1271, align 8, !tbaa !5
  %1333 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 12
  %1334 = load float, float addrspace(3)* %1333, align 16, !tbaa !5
  %1335 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 14), align 8, !tbaa !5
  %1336 = fmul contract float %1334, %1335
  %1337 = fsub contract float %1332, %1336
  store float %1337, float addrspace(3)* %1271, align 8, !tbaa !5
  %1338 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 13
  %1339 = load float, float addrspace(3)* %1338, align 4, !tbaa !5
  %1340 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 14), align 8, !tbaa !5
  %1341 = fmul contract float %1339, %1340
  %1342 = fsub contract float %1337, %1341
  store float %1342, float addrspace(3)* %1271, align 8, !tbaa !5
  %1343 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 14), align 8, !tbaa !5
  %1344 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 14
  %1345 = fdiv contract float %1342, %1343
  store float %1345, float addrspace(3)* %1344, align 8, !tbaa !5
  br label %1346

1346:                                             ; preds = %1270, %1268
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %1269, label %1347, label %1424

1347:                                             ; preds = %1346
  %1348 = load float, float addrspace(3)* %133, align 4, !tbaa !5
  %1349 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 0), align 16, !tbaa !5
  %1350 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %1351 = load float, float addrspace(3)* %1350, align 4, !tbaa !5
  %1352 = fmul contract float %1349, %1351
  %1353 = fsub contract float %1348, %1352
  store float %1353, float addrspace(3)* %133, align 4, !tbaa !5
  %1354 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 1), align 4, !tbaa !5
  %1355 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %1356 = load float, float addrspace(3)* %1355, align 4, !tbaa !5
  %1357 = fmul contract float %1354, %1356
  %1358 = fsub contract float %1353, %1357
  store float %1358, float addrspace(3)* %133, align 4, !tbaa !5
  %1359 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 2), align 8, !tbaa !5
  %1360 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %1361 = load float, float addrspace(3)* %1360, align 4, !tbaa !5
  %1362 = fmul contract float %1359, %1361
  %1363 = fsub contract float %1358, %1362
  store float %1363, float addrspace(3)* %133, align 4, !tbaa !5
  %1364 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 3), align 4, !tbaa !5
  %1365 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %1366 = load float, float addrspace(3)* %1365, align 4, !tbaa !5
  %1367 = fmul contract float %1364, %1366
  %1368 = fsub contract float %1363, %1367
  store float %1368, float addrspace(3)* %133, align 4, !tbaa !5
  %1369 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 4), align 16, !tbaa !5
  %1370 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %1371 = load float, float addrspace(3)* %1370, align 4, !tbaa !5
  %1372 = fmul contract float %1369, %1371
  %1373 = fsub contract float %1368, %1372
  store float %1373, float addrspace(3)* %133, align 4, !tbaa !5
  %1374 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 5), align 4, !tbaa !5
  %1375 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %1376 = load float, float addrspace(3)* %1375, align 4, !tbaa !5
  %1377 = fmul contract float %1374, %1376
  %1378 = fsub contract float %1373, %1377
  store float %1378, float addrspace(3)* %133, align 4, !tbaa !5
  %1379 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 6), align 8, !tbaa !5
  %1380 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %1381 = load float, float addrspace(3)* %1380, align 4, !tbaa !5
  %1382 = fmul contract float %1379, %1381
  %1383 = fsub contract float %1378, %1382
  store float %1383, float addrspace(3)* %133, align 4, !tbaa !5
  %1384 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 7), align 4, !tbaa !5
  %1385 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %1386 = load float, float addrspace(3)* %1385, align 4, !tbaa !5
  %1387 = fmul contract float %1384, %1386
  %1388 = fsub contract float %1383, %1387
  store float %1388, float addrspace(3)* %133, align 4, !tbaa !5
  %1389 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 8), align 16, !tbaa !5
  %1390 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %1391 = load float, float addrspace(3)* %1390, align 4, !tbaa !5
  %1392 = fmul contract float %1389, %1391
  %1393 = fsub contract float %1388, %1392
  store float %1393, float addrspace(3)* %133, align 4, !tbaa !5
  %1394 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 9), align 4, !tbaa !5
  %1395 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %1396 = load float, float addrspace(3)* %1395, align 4, !tbaa !5
  %1397 = fmul contract float %1394, %1396
  %1398 = fsub contract float %1393, %1397
  store float %1398, float addrspace(3)* %133, align 4, !tbaa !5
  %1399 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 10), align 8, !tbaa !5
  %1400 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 %6
  %1401 = load float, float addrspace(3)* %1400, align 4, !tbaa !5
  %1402 = fmul contract float %1399, %1401
  %1403 = fsub contract float %1398, %1402
  store float %1403, float addrspace(3)* %133, align 4, !tbaa !5
  %1404 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 11), align 4, !tbaa !5
  %1405 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 %6
  %1406 = load float, float addrspace(3)* %1405, align 4, !tbaa !5
  %1407 = fmul contract float %1404, %1406
  %1408 = fsub contract float %1403, %1407
  store float %1408, float addrspace(3)* %133, align 4, !tbaa !5
  %1409 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 12), align 16, !tbaa !5
  %1410 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 %6
  %1411 = load float, float addrspace(3)* %1410, align 4, !tbaa !5
  %1412 = fmul contract float %1409, %1411
  %1413 = fsub contract float %1408, %1412
  store float %1413, float addrspace(3)* %133, align 4, !tbaa !5
  %1414 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 13), align 4, !tbaa !5
  %1415 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 %6
  %1416 = load float, float addrspace(3)* %1415, align 4, !tbaa !5
  %1417 = fmul contract float %1414, %1416
  %1418 = fsub contract float %1413, %1417
  store float %1418, float addrspace(3)* %133, align 4, !tbaa !5
  %1419 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 14), align 8, !tbaa !5
  %1420 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 %6
  %1421 = load float, float addrspace(3)* %1420, align 4, !tbaa !5
  %1422 = fmul contract float %1419, %1421
  %1423 = fsub contract float %1418, %1422
  store float %1423, float addrspace(3)* %133, align 4, !tbaa !5
  br label %1424

1424:                                             ; preds = %1347, %1346
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %1425 = add nsw i32 %2, 1
  %1426 = mul nsw i32 %1425, %1
  %1427 = add nsw i32 %1426, %2
  %1428 = load i32, i32 addrspace(3)* %22, align 4, !tbaa !5
  %1429 = sext i32 %1427 to i64
  %1430 = add nsw i64 %1429, %7
  %1431 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1430
  %1432 = bitcast float addrspace(1)* %1431 to i32 addrspace(1)*
  store i32 %1428, i32 addrspace(1)* %1432, align 4, !tbaa !5
  %1433 = add nsw i32 %1427, %1
  %1434 = load i32, i32 addrspace(3)* %30, align 4, !tbaa !5
  %1435 = sext i32 %1433 to i64
  %1436 = add nsw i64 %1435, %7
  %1437 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1436
  %1438 = bitcast float addrspace(1)* %1437 to i32 addrspace(1)*
  store i32 %1434, i32 addrspace(1)* %1438, align 4, !tbaa !5
  %1439 = add nsw i32 %1433, %1
  %1440 = load i32, i32 addrspace(3)* %38, align 4, !tbaa !5
  %1441 = sext i32 %1439 to i64
  %1442 = add nsw i64 %1441, %7
  %1443 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1442
  %1444 = bitcast float addrspace(1)* %1443 to i32 addrspace(1)*
  store i32 %1440, i32 addrspace(1)* %1444, align 4, !tbaa !5
  %1445 = add nsw i32 %1439, %1
  %1446 = load i32, i32 addrspace(3)* %46, align 4, !tbaa !5
  %1447 = sext i32 %1445 to i64
  %1448 = add nsw i64 %1447, %7
  %1449 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1448
  %1450 = bitcast float addrspace(1)* %1449 to i32 addrspace(1)*
  store i32 %1446, i32 addrspace(1)* %1450, align 4, !tbaa !5
  %1451 = add nsw i32 %1445, %1
  %1452 = load i32, i32 addrspace(3)* %54, align 4, !tbaa !5
  %1453 = sext i32 %1451 to i64
  %1454 = add nsw i64 %1453, %7
  %1455 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1454
  %1456 = bitcast float addrspace(1)* %1455 to i32 addrspace(1)*
  store i32 %1452, i32 addrspace(1)* %1456, align 4, !tbaa !5
  %1457 = add nsw i32 %1451, %1
  %1458 = load i32, i32 addrspace(3)* %62, align 4, !tbaa !5
  %1459 = sext i32 %1457 to i64
  %1460 = add nsw i64 %1459, %7
  %1461 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1460
  %1462 = bitcast float addrspace(1)* %1461 to i32 addrspace(1)*
  store i32 %1458, i32 addrspace(1)* %1462, align 4, !tbaa !5
  %1463 = add nsw i32 %1457, %1
  %1464 = load i32, i32 addrspace(3)* %70, align 4, !tbaa !5
  %1465 = sext i32 %1463 to i64
  %1466 = add nsw i64 %1465, %7
  %1467 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1466
  %1468 = bitcast float addrspace(1)* %1467 to i32 addrspace(1)*
  store i32 %1464, i32 addrspace(1)* %1468, align 4, !tbaa !5
  %1469 = add nsw i32 %1463, %1
  %1470 = load i32, i32 addrspace(3)* %78, align 4, !tbaa !5
  %1471 = sext i32 %1469 to i64
  %1472 = add nsw i64 %1471, %7
  %1473 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1472
  %1474 = bitcast float addrspace(1)* %1473 to i32 addrspace(1)*
  store i32 %1470, i32 addrspace(1)* %1474, align 4, !tbaa !5
  %1475 = add nsw i32 %1469, %1
  %1476 = load i32, i32 addrspace(3)* %86, align 4, !tbaa !5
  %1477 = sext i32 %1475 to i64
  %1478 = add nsw i64 %1477, %7
  %1479 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1478
  %1480 = bitcast float addrspace(1)* %1479 to i32 addrspace(1)*
  store i32 %1476, i32 addrspace(1)* %1480, align 4, !tbaa !5
  %1481 = add nsw i32 %1475, %1
  %1482 = load i32, i32 addrspace(3)* %94, align 4, !tbaa !5
  %1483 = sext i32 %1481 to i64
  %1484 = add nsw i64 %1483, %7
  %1485 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1484
  %1486 = bitcast float addrspace(1)* %1485 to i32 addrspace(1)*
  store i32 %1482, i32 addrspace(1)* %1486, align 4, !tbaa !5
  %1487 = add nsw i32 %1481, %1
  %1488 = load i32, i32 addrspace(3)* %102, align 4, !tbaa !5
  %1489 = sext i32 %1487 to i64
  %1490 = add nsw i64 %1489, %7
  %1491 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1490
  %1492 = bitcast float addrspace(1)* %1491 to i32 addrspace(1)*
  store i32 %1488, i32 addrspace(1)* %1492, align 4, !tbaa !5
  %1493 = add nsw i32 %1487, %1
  %1494 = load i32, i32 addrspace(3)* %110, align 4, !tbaa !5
  %1495 = sext i32 %1493 to i64
  %1496 = add nsw i64 %1495, %7
  %1497 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1496
  %1498 = bitcast float addrspace(1)* %1497 to i32 addrspace(1)*
  store i32 %1494, i32 addrspace(1)* %1498, align 4, !tbaa !5
  %1499 = add nsw i32 %1493, %1
  %1500 = load i32, i32 addrspace(3)* %118, align 4, !tbaa !5
  %1501 = sext i32 %1499 to i64
  %1502 = add nsw i64 %1501, %7
  %1503 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1502
  %1504 = bitcast float addrspace(1)* %1503 to i32 addrspace(1)*
  store i32 %1500, i32 addrspace(1)* %1504, align 4, !tbaa !5
  %1505 = add nsw i32 %1499, %1
  %1506 = load i32, i32 addrspace(3)* %126, align 4, !tbaa !5
  %1507 = sext i32 %1505 to i64
  %1508 = add nsw i64 %1507, %7
  %1509 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1508
  %1510 = bitcast float addrspace(1)* %1509 to i32 addrspace(1)*
  store i32 %1506, i32 addrspace(1)* %1510, align 4, !tbaa !5
  %1511 = add nsw i32 %1505, %1
  %1512 = load i32, i32 addrspace(3)* %134, align 4, !tbaa !5
  %1513 = sext i32 %1511 to i64
  %1514 = add nsw i64 %1513, %7
  %1515 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1514
  %1516 = bitcast float addrspace(1)* %1515 to i32 addrspace(1)*
  store i32 %1512, i32 addrspace(1)* %1516, align 4, !tbaa !5
  ret void
}

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z13lud_perimeterPfii(float addrspace(1)* nocapture %0, i32 %1, i32 %2) local_unnamed_addr #0 {
  %4 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !4
  %5 = zext i32 %4 to i64
  %6 = icmp ult i32 %4, 16
  br i1 %6, label %7, label %194

7:                                                ; preds = %3
  %8 = mul nsw i32 %2, %1
  %9 = add nsw i32 %8, %2
  %10 = add nsw i32 %9, %4
  %11 = sext i32 %10 to i64
  %12 = getelementptr inbounds float, float addrspace(1)* %0, i64 %11
  %13 = bitcast float addrspace(1)* %12 to i32 addrspace(1)*
  %14 = load i32, i32 addrspace(1)* %13, align 4, !tbaa !5
  %15 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 %4
  %16 = bitcast float addrspace(3)* %15 to i32 addrspace(3)*
  store i32 %14, i32 addrspace(3)* %16, align 4, !tbaa !5
  %17 = add nsw i32 %9, %1
  %18 = add nsw i32 %17, %4
  %19 = sext i32 %18 to i64
  %20 = getelementptr inbounds float, float addrspace(1)* %0, i64 %19
  %21 = bitcast float addrspace(1)* %20 to i32 addrspace(1)*
  %22 = load i32, i32 addrspace(1)* %21, align 4, !tbaa !5
  %23 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 %4
  %24 = bitcast float addrspace(3)* %23 to i32 addrspace(3)*
  store i32 %22, i32 addrspace(3)* %24, align 4, !tbaa !5
  %25 = add nsw i32 %17, %1
  %26 = add nsw i32 %25, %4
  %27 = sext i32 %26 to i64
  %28 = getelementptr inbounds float, float addrspace(1)* %0, i64 %27
  %29 = bitcast float addrspace(1)* %28 to i32 addrspace(1)*
  %30 = load i32, i32 addrspace(1)* %29, align 4, !tbaa !5
  %31 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 %4
  %32 = bitcast float addrspace(3)* %31 to i32 addrspace(3)*
  store i32 %30, i32 addrspace(3)* %32, align 4, !tbaa !5
  %33 = add nsw i32 %25, %1
  %34 = add nsw i32 %33, %4
  %35 = sext i32 %34 to i64
  %36 = getelementptr inbounds float, float addrspace(1)* %0, i64 %35
  %37 = bitcast float addrspace(1)* %36 to i32 addrspace(1)*
  %38 = load i32, i32 addrspace(1)* %37, align 4, !tbaa !5
  %39 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 %4
  %40 = bitcast float addrspace(3)* %39 to i32 addrspace(3)*
  store i32 %38, i32 addrspace(3)* %40, align 4, !tbaa !5
  %41 = add nsw i32 %33, %1
  %42 = add nsw i32 %41, %4
  %43 = sext i32 %42 to i64
  %44 = getelementptr inbounds float, float addrspace(1)* %0, i64 %43
  %45 = bitcast float addrspace(1)* %44 to i32 addrspace(1)*
  %46 = load i32, i32 addrspace(1)* %45, align 4, !tbaa !5
  %47 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 %4
  %48 = bitcast float addrspace(3)* %47 to i32 addrspace(3)*
  store i32 %46, i32 addrspace(3)* %48, align 4, !tbaa !5
  %49 = add nsw i32 %41, %1
  %50 = add nsw i32 %49, %4
  %51 = sext i32 %50 to i64
  %52 = getelementptr inbounds float, float addrspace(1)* %0, i64 %51
  %53 = bitcast float addrspace(1)* %52 to i32 addrspace(1)*
  %54 = load i32, i32 addrspace(1)* %53, align 4, !tbaa !5
  %55 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 %4
  %56 = bitcast float addrspace(3)* %55 to i32 addrspace(3)*
  store i32 %54, i32 addrspace(3)* %56, align 4, !tbaa !5
  %57 = add nsw i32 %49, %1
  %58 = add nsw i32 %57, %4
  %59 = sext i32 %58 to i64
  %60 = getelementptr inbounds float, float addrspace(1)* %0, i64 %59
  %61 = bitcast float addrspace(1)* %60 to i32 addrspace(1)*
  %62 = load i32, i32 addrspace(1)* %61, align 4, !tbaa !5
  %63 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 %4
  %64 = bitcast float addrspace(3)* %63 to i32 addrspace(3)*
  store i32 %62, i32 addrspace(3)* %64, align 4, !tbaa !5
  %65 = add nsw i32 %57, %1
  %66 = add nsw i32 %65, %4
  %67 = sext i32 %66 to i64
  %68 = getelementptr inbounds float, float addrspace(1)* %0, i64 %67
  %69 = bitcast float addrspace(1)* %68 to i32 addrspace(1)*
  %70 = load i32, i32 addrspace(1)* %69, align 4, !tbaa !5
  %71 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 %4
  %72 = bitcast float addrspace(3)* %71 to i32 addrspace(3)*
  store i32 %70, i32 addrspace(3)* %72, align 4, !tbaa !5
  %73 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %74 = zext i32 %73 to i64
  %75 = shl nuw nsw i64 %74, 4
  %76 = add nuw nsw i64 %5, 16
  %77 = add nuw nsw i64 %76, %75
  %78 = sext i32 %9 to i64
  %79 = add nsw i64 %77, %78
  %80 = getelementptr inbounds float, float addrspace(1)* %0, i64 %79
  %81 = bitcast float addrspace(1)* %80 to i32 addrspace(1)*
  %82 = load i32, i32 addrspace(1)* %81, align 4, !tbaa !5
  %83 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %84 = bitcast float addrspace(3)* %83 to i32 addrspace(3)*
  store i32 %82, i32 addrspace(3)* %84, align 4, !tbaa !5
  %85 = sext i32 %17 to i64
  %86 = add nsw i64 %77, %85
  %87 = getelementptr inbounds float, float addrspace(1)* %0, i64 %86
  %88 = bitcast float addrspace(1)* %87 to i32 addrspace(1)*
  %89 = load i32, i32 addrspace(1)* %88, align 4, !tbaa !5
  %90 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %91 = bitcast float addrspace(3)* %90 to i32 addrspace(3)*
  store i32 %89, i32 addrspace(3)* %91, align 4, !tbaa !5
  %92 = sext i32 %25 to i64
  %93 = add nsw i64 %77, %92
  %94 = getelementptr inbounds float, float addrspace(1)* %0, i64 %93
  %95 = bitcast float addrspace(1)* %94 to i32 addrspace(1)*
  %96 = load i32, i32 addrspace(1)* %95, align 4, !tbaa !5
  %97 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %98 = bitcast float addrspace(3)* %97 to i32 addrspace(3)*
  store i32 %96, i32 addrspace(3)* %98, align 4, !tbaa !5
  %99 = sext i32 %33 to i64
  %100 = add nsw i64 %77, %99
  %101 = getelementptr inbounds float, float addrspace(1)* %0, i64 %100
  %102 = bitcast float addrspace(1)* %101 to i32 addrspace(1)*
  %103 = load i32, i32 addrspace(1)* %102, align 4, !tbaa !5
  %104 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %105 = bitcast float addrspace(3)* %104 to i32 addrspace(3)*
  store i32 %103, i32 addrspace(3)* %105, align 4, !tbaa !5
  %106 = sext i32 %41 to i64
  %107 = add nsw i64 %77, %106
  %108 = getelementptr inbounds float, float addrspace(1)* %0, i64 %107
  %109 = bitcast float addrspace(1)* %108 to i32 addrspace(1)*
  %110 = load i32, i32 addrspace(1)* %109, align 4, !tbaa !5
  %111 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %112 = bitcast float addrspace(3)* %111 to i32 addrspace(3)*
  store i32 %110, i32 addrspace(3)* %112, align 4, !tbaa !5
  %113 = sext i32 %49 to i64
  %114 = add nsw i64 %77, %113
  %115 = getelementptr inbounds float, float addrspace(1)* %0, i64 %114
  %116 = bitcast float addrspace(1)* %115 to i32 addrspace(1)*
  %117 = load i32, i32 addrspace(1)* %116, align 4, !tbaa !5
  %118 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %119 = bitcast float addrspace(3)* %118 to i32 addrspace(3)*
  store i32 %117, i32 addrspace(3)* %119, align 4, !tbaa !5
  %120 = sext i32 %57 to i64
  %121 = add nsw i64 %77, %120
  %122 = getelementptr inbounds float, float addrspace(1)* %0, i64 %121
  %123 = bitcast float addrspace(1)* %122 to i32 addrspace(1)*
  %124 = load i32, i32 addrspace(1)* %123, align 4, !tbaa !5
  %125 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %126 = bitcast float addrspace(3)* %125 to i32 addrspace(3)*
  store i32 %124, i32 addrspace(3)* %126, align 4, !tbaa !5
  %127 = sext i32 %65 to i64
  %128 = add nsw i64 %77, %127
  %129 = getelementptr inbounds float, float addrspace(1)* %0, i64 %128
  %130 = bitcast float addrspace(1)* %129 to i32 addrspace(1)*
  %131 = load i32, i32 addrspace(1)* %130, align 4, !tbaa !5
  %132 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %133 = bitcast float addrspace(3)* %132 to i32 addrspace(3)*
  store i32 %131, i32 addrspace(3)* %133, align 4, !tbaa !5
  %134 = add nsw i32 %65, %1
  %135 = sext i32 %134 to i64
  %136 = add nsw i64 %77, %135
  %137 = getelementptr inbounds float, float addrspace(1)* %0, i64 %136
  %138 = bitcast float addrspace(1)* %137 to i32 addrspace(1)*
  %139 = load i32, i32 addrspace(1)* %138, align 4, !tbaa !5
  %140 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %141 = bitcast float addrspace(3)* %140 to i32 addrspace(3)*
  store i32 %139, i32 addrspace(3)* %141, align 4, !tbaa !5
  %142 = add nsw i32 %134, %1
  %143 = sext i32 %142 to i64
  %144 = add nsw i64 %77, %143
  %145 = getelementptr inbounds float, float addrspace(1)* %0, i64 %144
  %146 = bitcast float addrspace(1)* %145 to i32 addrspace(1)*
  %147 = load i32, i32 addrspace(1)* %146, align 4, !tbaa !5
  %148 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %149 = bitcast float addrspace(3)* %148 to i32 addrspace(3)*
  store i32 %147, i32 addrspace(3)* %149, align 4, !tbaa !5
  %150 = add nsw i32 %142, %1
  %151 = sext i32 %150 to i64
  %152 = add nsw i64 %77, %151
  %153 = getelementptr inbounds float, float addrspace(1)* %0, i64 %152
  %154 = bitcast float addrspace(1)* %153 to i32 addrspace(1)*
  %155 = load i32, i32 addrspace(1)* %154, align 4, !tbaa !5
  %156 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %157 = bitcast float addrspace(3)* %156 to i32 addrspace(3)*
  store i32 %155, i32 addrspace(3)* %157, align 4, !tbaa !5
  %158 = add nsw i32 %150, %1
  %159 = sext i32 %158 to i64
  %160 = add nsw i64 %77, %159
  %161 = getelementptr inbounds float, float addrspace(1)* %0, i64 %160
  %162 = bitcast float addrspace(1)* %161 to i32 addrspace(1)*
  %163 = load i32, i32 addrspace(1)* %162, align 4, !tbaa !5
  %164 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %165 = bitcast float addrspace(3)* %164 to i32 addrspace(3)*
  store i32 %163, i32 addrspace(3)* %165, align 4, !tbaa !5
  %166 = add nsw i32 %158, %1
  %167 = sext i32 %166 to i64
  %168 = add nsw i64 %77, %167
  %169 = getelementptr inbounds float, float addrspace(1)* %0, i64 %168
  %170 = bitcast float addrspace(1)* %169 to i32 addrspace(1)*
  %171 = load i32, i32 addrspace(1)* %170, align 4, !tbaa !5
  %172 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %173 = bitcast float addrspace(3)* %172 to i32 addrspace(3)*
  store i32 %171, i32 addrspace(3)* %173, align 4, !tbaa !5
  %174 = add nsw i32 %166, %1
  %175 = sext i32 %174 to i64
  %176 = add nsw i64 %77, %175
  %177 = getelementptr inbounds float, float addrspace(1)* %0, i64 %176
  %178 = bitcast float addrspace(1)* %177 to i32 addrspace(1)*
  %179 = load i32, i32 addrspace(1)* %178, align 4, !tbaa !5
  %180 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %181 = bitcast float addrspace(3)* %180 to i32 addrspace(3)*
  store i32 %179, i32 addrspace(3)* %181, align 4, !tbaa !5
  %182 = add nsw i32 %174, %1
  %183 = sext i32 %182 to i64
  %184 = add nsw i64 %77, %183
  %185 = getelementptr inbounds float, float addrspace(1)* %0, i64 %184
  %186 = bitcast float addrspace(1)* %185 to i32 addrspace(1)*
  %187 = load i32, i32 addrspace(1)* %186, align 4, !tbaa !5
  %188 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %189 = bitcast float addrspace(3)* %188 to i32 addrspace(3)*
  store i32 %187, i32 addrspace(3)* %189, align 4, !tbaa !5
  %190 = add nsw i32 %182, %1
  %191 = sext i32 %190 to i64
  %192 = add nsw i64 %77, %191
  %193 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  br label %391

194:                                              ; preds = %3
  %195 = add nsw i32 %4, -16
  %196 = add nsw i32 %2, 8
  %197 = mul nsw i32 %196, %1
  %198 = add nsw i32 %197, %2
  %199 = add nsw i32 %198, %195
  %200 = sext i32 %199 to i64
  %201 = getelementptr inbounds float, float addrspace(1)* %0, i64 %200
  %202 = bitcast float addrspace(1)* %201 to i32 addrspace(1)*
  %203 = load i32, i32 addrspace(1)* %202, align 4, !tbaa !5
  %204 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 %195
  %205 = bitcast float addrspace(3)* %204 to i32 addrspace(3)*
  store i32 %203, i32 addrspace(3)* %205, align 4, !tbaa !5
  %206 = add nsw i32 %198, %1
  %207 = add nsw i32 %206, %195
  %208 = sext i32 %207 to i64
  %209 = getelementptr inbounds float, float addrspace(1)* %0, i64 %208
  %210 = bitcast float addrspace(1)* %209 to i32 addrspace(1)*
  %211 = load i32, i32 addrspace(1)* %210, align 4, !tbaa !5
  %212 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 %195
  %213 = bitcast float addrspace(3)* %212 to i32 addrspace(3)*
  store i32 %211, i32 addrspace(3)* %213, align 4, !tbaa !5
  %214 = add nsw i32 %206, %1
  %215 = add nsw i32 %214, %195
  %216 = sext i32 %215 to i64
  %217 = getelementptr inbounds float, float addrspace(1)* %0, i64 %216
  %218 = bitcast float addrspace(1)* %217 to i32 addrspace(1)*
  %219 = load i32, i32 addrspace(1)* %218, align 4, !tbaa !5
  %220 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 %195
  %221 = bitcast float addrspace(3)* %220 to i32 addrspace(3)*
  store i32 %219, i32 addrspace(3)* %221, align 4, !tbaa !5
  %222 = add nsw i32 %214, %1
  %223 = add nsw i32 %222, %195
  %224 = sext i32 %223 to i64
  %225 = getelementptr inbounds float, float addrspace(1)* %0, i64 %224
  %226 = bitcast float addrspace(1)* %225 to i32 addrspace(1)*
  %227 = load i32, i32 addrspace(1)* %226, align 4, !tbaa !5
  %228 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 %195
  %229 = bitcast float addrspace(3)* %228 to i32 addrspace(3)*
  store i32 %227, i32 addrspace(3)* %229, align 4, !tbaa !5
  %230 = add nsw i32 %222, %1
  %231 = add nsw i32 %230, %195
  %232 = sext i32 %231 to i64
  %233 = getelementptr inbounds float, float addrspace(1)* %0, i64 %232
  %234 = bitcast float addrspace(1)* %233 to i32 addrspace(1)*
  %235 = load i32, i32 addrspace(1)* %234, align 4, !tbaa !5
  %236 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 %195
  %237 = bitcast float addrspace(3)* %236 to i32 addrspace(3)*
  store i32 %235, i32 addrspace(3)* %237, align 4, !tbaa !5
  %238 = add nsw i32 %230, %1
  %239 = add nsw i32 %238, %195
  %240 = sext i32 %239 to i64
  %241 = getelementptr inbounds float, float addrspace(1)* %0, i64 %240
  %242 = bitcast float addrspace(1)* %241 to i32 addrspace(1)*
  %243 = load i32, i32 addrspace(1)* %242, align 4, !tbaa !5
  %244 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 %195
  %245 = bitcast float addrspace(3)* %244 to i32 addrspace(3)*
  store i32 %243, i32 addrspace(3)* %245, align 4, !tbaa !5
  %246 = add nsw i32 %238, %1
  %247 = add nsw i32 %246, %195
  %248 = sext i32 %247 to i64
  %249 = getelementptr inbounds float, float addrspace(1)* %0, i64 %248
  %250 = bitcast float addrspace(1)* %249 to i32 addrspace(1)*
  %251 = load i32, i32 addrspace(1)* %250, align 4, !tbaa !5
  %252 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 %195
  %253 = bitcast float addrspace(3)* %252 to i32 addrspace(3)*
  store i32 %251, i32 addrspace(3)* %253, align 4, !tbaa !5
  %254 = add nsw i32 %246, %1
  %255 = add nsw i32 %254, %195
  %256 = sext i32 %255 to i64
  %257 = getelementptr inbounds float, float addrspace(1)* %0, i64 %256
  %258 = bitcast float addrspace(1)* %257 to i32 addrspace(1)*
  %259 = load i32, i32 addrspace(1)* %258, align 4, !tbaa !5
  %260 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 %195
  %261 = bitcast float addrspace(3)* %260 to i32 addrspace(3)*
  store i32 %259, i32 addrspace(3)* %261, align 4, !tbaa !5
  %262 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %263 = shl i32 %262, 4
  %264 = add i32 %2, 16
  %265 = add i32 %264, %263
  %266 = mul i32 %265, %1
  %267 = add i32 %266, %2
  %268 = add nsw i32 %267, %195
  %269 = sext i32 %268 to i64
  %270 = getelementptr inbounds float, float addrspace(1)* %0, i64 %269
  %271 = bitcast float addrspace(1)* %270 to i32 addrspace(1)*
  %272 = load i32, i32 addrspace(1)* %271, align 4, !tbaa !5
  %273 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 0, i32 %195
  %274 = bitcast float addrspace(3)* %273 to i32 addrspace(3)*
  store i32 %272, i32 addrspace(3)* %274, align 4, !tbaa !5
  %275 = add nsw i32 %267, %1
  %276 = add nsw i32 %275, %195
  %277 = sext i32 %276 to i64
  %278 = getelementptr inbounds float, float addrspace(1)* %0, i64 %277
  %279 = bitcast float addrspace(1)* %278 to i32 addrspace(1)*
  %280 = load i32, i32 addrspace(1)* %279, align 4, !tbaa !5
  %281 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 1, i32 %195
  %282 = bitcast float addrspace(3)* %281 to i32 addrspace(3)*
  store i32 %280, i32 addrspace(3)* %282, align 4, !tbaa !5
  %283 = add nsw i32 %275, %1
  %284 = add nsw i32 %283, %195
  %285 = sext i32 %284 to i64
  %286 = getelementptr inbounds float, float addrspace(1)* %0, i64 %285
  %287 = bitcast float addrspace(1)* %286 to i32 addrspace(1)*
  %288 = load i32, i32 addrspace(1)* %287, align 4, !tbaa !5
  %289 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 2, i32 %195
  %290 = bitcast float addrspace(3)* %289 to i32 addrspace(3)*
  store i32 %288, i32 addrspace(3)* %290, align 4, !tbaa !5
  %291 = add nsw i32 %283, %1
  %292 = add nsw i32 %291, %195
  %293 = sext i32 %292 to i64
  %294 = getelementptr inbounds float, float addrspace(1)* %0, i64 %293
  %295 = bitcast float addrspace(1)* %294 to i32 addrspace(1)*
  %296 = load i32, i32 addrspace(1)* %295, align 4, !tbaa !5
  %297 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 3, i32 %195
  %298 = bitcast float addrspace(3)* %297 to i32 addrspace(3)*
  store i32 %296, i32 addrspace(3)* %298, align 4, !tbaa !5
  %299 = add nsw i32 %291, %1
  %300 = add nsw i32 %299, %195
  %301 = sext i32 %300 to i64
  %302 = getelementptr inbounds float, float addrspace(1)* %0, i64 %301
  %303 = bitcast float addrspace(1)* %302 to i32 addrspace(1)*
  %304 = load i32, i32 addrspace(1)* %303, align 4, !tbaa !5
  %305 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 4, i32 %195
  %306 = bitcast float addrspace(3)* %305 to i32 addrspace(3)*
  store i32 %304, i32 addrspace(3)* %306, align 4, !tbaa !5
  %307 = add nsw i32 %299, %1
  %308 = add nsw i32 %307, %195
  %309 = sext i32 %308 to i64
  %310 = getelementptr inbounds float, float addrspace(1)* %0, i64 %309
  %311 = bitcast float addrspace(1)* %310 to i32 addrspace(1)*
  %312 = load i32, i32 addrspace(1)* %311, align 4, !tbaa !5
  %313 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 5, i32 %195
  %314 = bitcast float addrspace(3)* %313 to i32 addrspace(3)*
  store i32 %312, i32 addrspace(3)* %314, align 4, !tbaa !5
  %315 = add nsw i32 %307, %1
  %316 = add nsw i32 %315, %195
  %317 = sext i32 %316 to i64
  %318 = getelementptr inbounds float, float addrspace(1)* %0, i64 %317
  %319 = bitcast float addrspace(1)* %318 to i32 addrspace(1)*
  %320 = load i32, i32 addrspace(1)* %319, align 4, !tbaa !5
  %321 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 6, i32 %195
  %322 = bitcast float addrspace(3)* %321 to i32 addrspace(3)*
  store i32 %320, i32 addrspace(3)* %322, align 4, !tbaa !5
  %323 = add nsw i32 %315, %1
  %324 = add nsw i32 %323, %195
  %325 = sext i32 %324 to i64
  %326 = getelementptr inbounds float, float addrspace(1)* %0, i64 %325
  %327 = bitcast float addrspace(1)* %326 to i32 addrspace(1)*
  %328 = load i32, i32 addrspace(1)* %327, align 4, !tbaa !5
  %329 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 7, i32 %195
  %330 = bitcast float addrspace(3)* %329 to i32 addrspace(3)*
  store i32 %328, i32 addrspace(3)* %330, align 4, !tbaa !5
  %331 = add nsw i32 %323, %1
  %332 = add nsw i32 %331, %195
  %333 = sext i32 %332 to i64
  %334 = getelementptr inbounds float, float addrspace(1)* %0, i64 %333
  %335 = bitcast float addrspace(1)* %334 to i32 addrspace(1)*
  %336 = load i32, i32 addrspace(1)* %335, align 4, !tbaa !5
  %337 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 8, i32 %195
  %338 = bitcast float addrspace(3)* %337 to i32 addrspace(3)*
  store i32 %336, i32 addrspace(3)* %338, align 4, !tbaa !5
  %339 = add nsw i32 %331, %1
  %340 = add nsw i32 %339, %195
  %341 = sext i32 %340 to i64
  %342 = getelementptr inbounds float, float addrspace(1)* %0, i64 %341
  %343 = bitcast float addrspace(1)* %342 to i32 addrspace(1)*
  %344 = load i32, i32 addrspace(1)* %343, align 4, !tbaa !5
  %345 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 9, i32 %195
  %346 = bitcast float addrspace(3)* %345 to i32 addrspace(3)*
  store i32 %344, i32 addrspace(3)* %346, align 4, !tbaa !5
  %347 = add nsw i32 %339, %1
  %348 = add nsw i32 %347, %195
  %349 = sext i32 %348 to i64
  %350 = getelementptr inbounds float, float addrspace(1)* %0, i64 %349
  %351 = bitcast float addrspace(1)* %350 to i32 addrspace(1)*
  %352 = load i32, i32 addrspace(1)* %351, align 4, !tbaa !5
  %353 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 10, i32 %195
  %354 = bitcast float addrspace(3)* %353 to i32 addrspace(3)*
  store i32 %352, i32 addrspace(3)* %354, align 4, !tbaa !5
  %355 = add nsw i32 %347, %1
  %356 = add nsw i32 %355, %195
  %357 = sext i32 %356 to i64
  %358 = getelementptr inbounds float, float addrspace(1)* %0, i64 %357
  %359 = bitcast float addrspace(1)* %358 to i32 addrspace(1)*
  %360 = load i32, i32 addrspace(1)* %359, align 4, !tbaa !5
  %361 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 11, i32 %195
  %362 = bitcast float addrspace(3)* %361 to i32 addrspace(3)*
  store i32 %360, i32 addrspace(3)* %362, align 4, !tbaa !5
  %363 = add nsw i32 %355, %1
  %364 = add nsw i32 %363, %195
  %365 = sext i32 %364 to i64
  %366 = getelementptr inbounds float, float addrspace(1)* %0, i64 %365
  %367 = bitcast float addrspace(1)* %366 to i32 addrspace(1)*
  %368 = load i32, i32 addrspace(1)* %367, align 4, !tbaa !5
  %369 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 12, i32 %195
  %370 = bitcast float addrspace(3)* %369 to i32 addrspace(3)*
  store i32 %368, i32 addrspace(3)* %370, align 4, !tbaa !5
  %371 = add nsw i32 %363, %1
  %372 = add nsw i32 %371, %195
  %373 = sext i32 %372 to i64
  %374 = getelementptr inbounds float, float addrspace(1)* %0, i64 %373
  %375 = bitcast float addrspace(1)* %374 to i32 addrspace(1)*
  %376 = load i32, i32 addrspace(1)* %375, align 4, !tbaa !5
  %377 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 13, i32 %195
  %378 = bitcast float addrspace(3)* %377 to i32 addrspace(3)*
  store i32 %376, i32 addrspace(3)* %378, align 4, !tbaa !5
  %379 = add nsw i32 %371, %1
  %380 = add nsw i32 %379, %195
  %381 = sext i32 %380 to i64
  %382 = getelementptr inbounds float, float addrspace(1)* %0, i64 %381
  %383 = bitcast float addrspace(1)* %382 to i32 addrspace(1)*
  %384 = load i32, i32 addrspace(1)* %383, align 4, !tbaa !5
  %385 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 14, i32 %195
  %386 = bitcast float addrspace(3)* %385 to i32 addrspace(3)*
  store i32 %384, i32 addrspace(3)* %386, align 4, !tbaa !5
  %387 = add nsw i32 %379, %1
  %388 = add nsw i32 %387, %195
  %389 = sext i32 %388 to i64
  %390 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 15, i32 %195
  br label %391

391:                                              ; preds = %194, %7
  %392 = phi float addrspace(3)* [ %390, %194 ], [ %193, %7 ]
  %393 = phi i64 [ %389, %194 ], [ %192, %7 ]
  %394 = getelementptr inbounds float, float addrspace(1)* %0, i64 %393
  %395 = bitcast float addrspace(1)* %394 to i32 addrspace(1)*
  %396 = load i32, i32 addrspace(1)* %395, align 4, !tbaa !5
  %397 = bitcast float addrspace(3)* %392 to i32 addrspace(3)*
  store i32 %396, i32 addrspace(3)* %397, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %6, label %398, label %1029

398:                                              ; preds = %391
  %399 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %400 = load float, float addrspace(3)* %399, align 4, !tbaa !5
  %401 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 0), align 16, !tbaa !5
  %402 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %403 = load float, float addrspace(3)* %402, align 4, !tbaa !5
  %404 = fmul contract float %401, %403
  %405 = fsub contract float %400, %404
  store float %405, float addrspace(3)* %399, align 4, !tbaa !5
  %406 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %407 = load float, float addrspace(3)* %406, align 4, !tbaa !5
  %408 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 0), align 16, !tbaa !5
  %409 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %410 = load float, float addrspace(3)* %409, align 4, !tbaa !5
  %411 = fmul contract float %408, %410
  %412 = fsub contract float %407, %411
  store float %412, float addrspace(3)* %406, align 4, !tbaa !5
  %413 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 1), align 4, !tbaa !5
  %414 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %415 = load float, float addrspace(3)* %414, align 4, !tbaa !5
  %416 = fmul contract float %413, %415
  %417 = fsub contract float %412, %416
  store float %417, float addrspace(3)* %406, align 4, !tbaa !5
  %418 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %419 = load float, float addrspace(3)* %418, align 4, !tbaa !5
  %420 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 0), align 16, !tbaa !5
  %421 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %422 = load float, float addrspace(3)* %421, align 4, !tbaa !5
  %423 = fmul contract float %420, %422
  %424 = fsub contract float %419, %423
  store float %424, float addrspace(3)* %418, align 4, !tbaa !5
  %425 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 1), align 4, !tbaa !5
  %426 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %427 = load float, float addrspace(3)* %426, align 4, !tbaa !5
  %428 = fmul contract float %425, %427
  %429 = fsub contract float %424, %428
  store float %429, float addrspace(3)* %418, align 4, !tbaa !5
  %430 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 2), align 8, !tbaa !5
  %431 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %432 = load float, float addrspace(3)* %431, align 4, !tbaa !5
  %433 = fmul contract float %430, %432
  %434 = fsub contract float %429, %433
  store float %434, float addrspace(3)* %418, align 4, !tbaa !5
  %435 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %436 = load float, float addrspace(3)* %435, align 4, !tbaa !5
  %437 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 0), align 16, !tbaa !5
  %438 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %439 = load float, float addrspace(3)* %438, align 4, !tbaa !5
  %440 = fmul contract float %437, %439
  %441 = fsub contract float %436, %440
  store float %441, float addrspace(3)* %435, align 4, !tbaa !5
  %442 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 1), align 4, !tbaa !5
  %443 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %444 = load float, float addrspace(3)* %443, align 4, !tbaa !5
  %445 = fmul contract float %442, %444
  %446 = fsub contract float %441, %445
  store float %446, float addrspace(3)* %435, align 4, !tbaa !5
  %447 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 2), align 8, !tbaa !5
  %448 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %449 = load float, float addrspace(3)* %448, align 4, !tbaa !5
  %450 = fmul contract float %447, %449
  %451 = fsub contract float %446, %450
  store float %451, float addrspace(3)* %435, align 4, !tbaa !5
  %452 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 3), align 4, !tbaa !5
  %453 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %454 = load float, float addrspace(3)* %453, align 4, !tbaa !5
  %455 = fmul contract float %452, %454
  %456 = fsub contract float %451, %455
  store float %456, float addrspace(3)* %435, align 4, !tbaa !5
  %457 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %458 = load float, float addrspace(3)* %457, align 4, !tbaa !5
  %459 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 0), align 16, !tbaa !5
  %460 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %461 = load float, float addrspace(3)* %460, align 4, !tbaa !5
  %462 = fmul contract float %459, %461
  %463 = fsub contract float %458, %462
  store float %463, float addrspace(3)* %457, align 4, !tbaa !5
  %464 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 1), align 4, !tbaa !5
  %465 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %466 = load float, float addrspace(3)* %465, align 4, !tbaa !5
  %467 = fmul contract float %464, %466
  %468 = fsub contract float %463, %467
  store float %468, float addrspace(3)* %457, align 4, !tbaa !5
  %469 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 2), align 8, !tbaa !5
  %470 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %471 = load float, float addrspace(3)* %470, align 4, !tbaa !5
  %472 = fmul contract float %469, %471
  %473 = fsub contract float %468, %472
  store float %473, float addrspace(3)* %457, align 4, !tbaa !5
  %474 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 3), align 4, !tbaa !5
  %475 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %476 = load float, float addrspace(3)* %475, align 4, !tbaa !5
  %477 = fmul contract float %474, %476
  %478 = fsub contract float %473, %477
  store float %478, float addrspace(3)* %457, align 4, !tbaa !5
  %479 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 4), align 16, !tbaa !5
  %480 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %481 = load float, float addrspace(3)* %480, align 4, !tbaa !5
  %482 = fmul contract float %479, %481
  %483 = fsub contract float %478, %482
  store float %483, float addrspace(3)* %457, align 4, !tbaa !5
  %484 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %485 = load float, float addrspace(3)* %484, align 4, !tbaa !5
  %486 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 0), align 16, !tbaa !5
  %487 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %488 = load float, float addrspace(3)* %487, align 4, !tbaa !5
  %489 = fmul contract float %486, %488
  %490 = fsub contract float %485, %489
  store float %490, float addrspace(3)* %484, align 4, !tbaa !5
  %491 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 1), align 4, !tbaa !5
  %492 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %493 = load float, float addrspace(3)* %492, align 4, !tbaa !5
  %494 = fmul contract float %491, %493
  %495 = fsub contract float %490, %494
  store float %495, float addrspace(3)* %484, align 4, !tbaa !5
  %496 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 2), align 8, !tbaa !5
  %497 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %498 = load float, float addrspace(3)* %497, align 4, !tbaa !5
  %499 = fmul contract float %496, %498
  %500 = fsub contract float %495, %499
  store float %500, float addrspace(3)* %484, align 4, !tbaa !5
  %501 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 3), align 4, !tbaa !5
  %502 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %503 = load float, float addrspace(3)* %502, align 4, !tbaa !5
  %504 = fmul contract float %501, %503
  %505 = fsub contract float %500, %504
  store float %505, float addrspace(3)* %484, align 4, !tbaa !5
  %506 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 4), align 16, !tbaa !5
  %507 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %508 = load float, float addrspace(3)* %507, align 4, !tbaa !5
  %509 = fmul contract float %506, %508
  %510 = fsub contract float %505, %509
  store float %510, float addrspace(3)* %484, align 4, !tbaa !5
  %511 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 5), align 4, !tbaa !5
  %512 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %513 = load float, float addrspace(3)* %512, align 4, !tbaa !5
  %514 = fmul contract float %511, %513
  %515 = fsub contract float %510, %514
  store float %515, float addrspace(3)* %484, align 4, !tbaa !5
  %516 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %517 = load float, float addrspace(3)* %516, align 4, !tbaa !5
  %518 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 0), align 16, !tbaa !5
  %519 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %520 = load float, float addrspace(3)* %519, align 4, !tbaa !5
  %521 = fmul contract float %518, %520
  %522 = fsub contract float %517, %521
  store float %522, float addrspace(3)* %516, align 4, !tbaa !5
  %523 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 1), align 4, !tbaa !5
  %524 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %525 = load float, float addrspace(3)* %524, align 4, !tbaa !5
  %526 = fmul contract float %523, %525
  %527 = fsub contract float %522, %526
  store float %527, float addrspace(3)* %516, align 4, !tbaa !5
  %528 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 2), align 8, !tbaa !5
  %529 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %530 = load float, float addrspace(3)* %529, align 4, !tbaa !5
  %531 = fmul contract float %528, %530
  %532 = fsub contract float %527, %531
  store float %532, float addrspace(3)* %516, align 4, !tbaa !5
  %533 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 3), align 4, !tbaa !5
  %534 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %535 = load float, float addrspace(3)* %534, align 4, !tbaa !5
  %536 = fmul contract float %533, %535
  %537 = fsub contract float %532, %536
  store float %537, float addrspace(3)* %516, align 4, !tbaa !5
  %538 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 4), align 16, !tbaa !5
  %539 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %540 = load float, float addrspace(3)* %539, align 4, !tbaa !5
  %541 = fmul contract float %538, %540
  %542 = fsub contract float %537, %541
  store float %542, float addrspace(3)* %516, align 4, !tbaa !5
  %543 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 5), align 4, !tbaa !5
  %544 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %545 = load float, float addrspace(3)* %544, align 4, !tbaa !5
  %546 = fmul contract float %543, %545
  %547 = fsub contract float %542, %546
  store float %547, float addrspace(3)* %516, align 4, !tbaa !5
  %548 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 6), align 8, !tbaa !5
  %549 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %550 = load float, float addrspace(3)* %549, align 4, !tbaa !5
  %551 = fmul contract float %548, %550
  %552 = fsub contract float %547, %551
  store float %552, float addrspace(3)* %516, align 4, !tbaa !5
  %553 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %554 = load float, float addrspace(3)* %553, align 4, !tbaa !5
  %555 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 0), align 16, !tbaa !5
  %556 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %557 = load float, float addrspace(3)* %556, align 4, !tbaa !5
  %558 = fmul contract float %555, %557
  %559 = fsub contract float %554, %558
  store float %559, float addrspace(3)* %553, align 4, !tbaa !5
  %560 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 1), align 4, !tbaa !5
  %561 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %562 = load float, float addrspace(3)* %561, align 4, !tbaa !5
  %563 = fmul contract float %560, %562
  %564 = fsub contract float %559, %563
  store float %564, float addrspace(3)* %553, align 4, !tbaa !5
  %565 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 2), align 8, !tbaa !5
  %566 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %567 = load float, float addrspace(3)* %566, align 4, !tbaa !5
  %568 = fmul contract float %565, %567
  %569 = fsub contract float %564, %568
  store float %569, float addrspace(3)* %553, align 4, !tbaa !5
  %570 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 3), align 4, !tbaa !5
  %571 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %572 = load float, float addrspace(3)* %571, align 4, !tbaa !5
  %573 = fmul contract float %570, %572
  %574 = fsub contract float %569, %573
  store float %574, float addrspace(3)* %553, align 4, !tbaa !5
  %575 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 4), align 16, !tbaa !5
  %576 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %577 = load float, float addrspace(3)* %576, align 4, !tbaa !5
  %578 = fmul contract float %575, %577
  %579 = fsub contract float %574, %578
  store float %579, float addrspace(3)* %553, align 4, !tbaa !5
  %580 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 5), align 4, !tbaa !5
  %581 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %582 = load float, float addrspace(3)* %581, align 4, !tbaa !5
  %583 = fmul contract float %580, %582
  %584 = fsub contract float %579, %583
  store float %584, float addrspace(3)* %553, align 4, !tbaa !5
  %585 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 6), align 8, !tbaa !5
  %586 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %587 = load float, float addrspace(3)* %586, align 4, !tbaa !5
  %588 = fmul contract float %585, %587
  %589 = fsub contract float %584, %588
  store float %589, float addrspace(3)* %553, align 4, !tbaa !5
  %590 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 7), align 4, !tbaa !5
  %591 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %592 = load float, float addrspace(3)* %591, align 4, !tbaa !5
  %593 = fmul contract float %590, %592
  %594 = fsub contract float %589, %593
  store float %594, float addrspace(3)* %553, align 4, !tbaa !5
  %595 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %596 = load float, float addrspace(3)* %595, align 4, !tbaa !5
  %597 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 0), align 16, !tbaa !5
  %598 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %599 = load float, float addrspace(3)* %598, align 4, !tbaa !5
  %600 = fmul contract float %597, %599
  %601 = fsub contract float %596, %600
  store float %601, float addrspace(3)* %595, align 4, !tbaa !5
  %602 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 1), align 4, !tbaa !5
  %603 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %604 = load float, float addrspace(3)* %603, align 4, !tbaa !5
  %605 = fmul contract float %602, %604
  %606 = fsub contract float %601, %605
  store float %606, float addrspace(3)* %595, align 4, !tbaa !5
  %607 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 2), align 8, !tbaa !5
  %608 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %609 = load float, float addrspace(3)* %608, align 4, !tbaa !5
  %610 = fmul contract float %607, %609
  %611 = fsub contract float %606, %610
  store float %611, float addrspace(3)* %595, align 4, !tbaa !5
  %612 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 3), align 4, !tbaa !5
  %613 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %614 = load float, float addrspace(3)* %613, align 4, !tbaa !5
  %615 = fmul contract float %612, %614
  %616 = fsub contract float %611, %615
  store float %616, float addrspace(3)* %595, align 4, !tbaa !5
  %617 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 4), align 16, !tbaa !5
  %618 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %619 = load float, float addrspace(3)* %618, align 4, !tbaa !5
  %620 = fmul contract float %617, %619
  %621 = fsub contract float %616, %620
  store float %621, float addrspace(3)* %595, align 4, !tbaa !5
  %622 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 5), align 4, !tbaa !5
  %623 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %624 = load float, float addrspace(3)* %623, align 4, !tbaa !5
  %625 = fmul contract float %622, %624
  %626 = fsub contract float %621, %625
  store float %626, float addrspace(3)* %595, align 4, !tbaa !5
  %627 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 6), align 8, !tbaa !5
  %628 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %629 = load float, float addrspace(3)* %628, align 4, !tbaa !5
  %630 = fmul contract float %627, %629
  %631 = fsub contract float %626, %630
  store float %631, float addrspace(3)* %595, align 4, !tbaa !5
  %632 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 7), align 4, !tbaa !5
  %633 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %634 = load float, float addrspace(3)* %633, align 4, !tbaa !5
  %635 = fmul contract float %632, %634
  %636 = fsub contract float %631, %635
  store float %636, float addrspace(3)* %595, align 4, !tbaa !5
  %637 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 8), align 16, !tbaa !5
  %638 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %639 = load float, float addrspace(3)* %638, align 4, !tbaa !5
  %640 = fmul contract float %637, %639
  %641 = fsub contract float %636, %640
  store float %641, float addrspace(3)* %595, align 4, !tbaa !5
  %642 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %643 = load float, float addrspace(3)* %642, align 4, !tbaa !5
  %644 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 0), align 16, !tbaa !5
  %645 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %646 = load float, float addrspace(3)* %645, align 4, !tbaa !5
  %647 = fmul contract float %644, %646
  %648 = fsub contract float %643, %647
  store float %648, float addrspace(3)* %642, align 4, !tbaa !5
  %649 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 1), align 4, !tbaa !5
  %650 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %651 = load float, float addrspace(3)* %650, align 4, !tbaa !5
  %652 = fmul contract float %649, %651
  %653 = fsub contract float %648, %652
  store float %653, float addrspace(3)* %642, align 4, !tbaa !5
  %654 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 2), align 8, !tbaa !5
  %655 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %656 = load float, float addrspace(3)* %655, align 4, !tbaa !5
  %657 = fmul contract float %654, %656
  %658 = fsub contract float %653, %657
  store float %658, float addrspace(3)* %642, align 4, !tbaa !5
  %659 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 3), align 4, !tbaa !5
  %660 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %661 = load float, float addrspace(3)* %660, align 4, !tbaa !5
  %662 = fmul contract float %659, %661
  %663 = fsub contract float %658, %662
  store float %663, float addrspace(3)* %642, align 4, !tbaa !5
  %664 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 4), align 16, !tbaa !5
  %665 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %666 = load float, float addrspace(3)* %665, align 4, !tbaa !5
  %667 = fmul contract float %664, %666
  %668 = fsub contract float %663, %667
  store float %668, float addrspace(3)* %642, align 4, !tbaa !5
  %669 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 5), align 4, !tbaa !5
  %670 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %671 = load float, float addrspace(3)* %670, align 4, !tbaa !5
  %672 = fmul contract float %669, %671
  %673 = fsub contract float %668, %672
  store float %673, float addrspace(3)* %642, align 4, !tbaa !5
  %674 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 6), align 8, !tbaa !5
  %675 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %676 = load float, float addrspace(3)* %675, align 4, !tbaa !5
  %677 = fmul contract float %674, %676
  %678 = fsub contract float %673, %677
  store float %678, float addrspace(3)* %642, align 4, !tbaa !5
  %679 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 7), align 4, !tbaa !5
  %680 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %681 = load float, float addrspace(3)* %680, align 4, !tbaa !5
  %682 = fmul contract float %679, %681
  %683 = fsub contract float %678, %682
  store float %683, float addrspace(3)* %642, align 4, !tbaa !5
  %684 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 8), align 16, !tbaa !5
  %685 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %686 = load float, float addrspace(3)* %685, align 4, !tbaa !5
  %687 = fmul contract float %684, %686
  %688 = fsub contract float %683, %687
  store float %688, float addrspace(3)* %642, align 4, !tbaa !5
  %689 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 9), align 4, !tbaa !5
  %690 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %691 = load float, float addrspace(3)* %690, align 4, !tbaa !5
  %692 = fmul contract float %689, %691
  %693 = fsub contract float %688, %692
  store float %693, float addrspace(3)* %642, align 4, !tbaa !5
  %694 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %695 = load float, float addrspace(3)* %694, align 4, !tbaa !5
  %696 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 0), align 16, !tbaa !5
  %697 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %698 = load float, float addrspace(3)* %697, align 4, !tbaa !5
  %699 = fmul contract float %696, %698
  %700 = fsub contract float %695, %699
  store float %700, float addrspace(3)* %694, align 4, !tbaa !5
  %701 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 1), align 4, !tbaa !5
  %702 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %703 = load float, float addrspace(3)* %702, align 4, !tbaa !5
  %704 = fmul contract float %701, %703
  %705 = fsub contract float %700, %704
  store float %705, float addrspace(3)* %694, align 4, !tbaa !5
  %706 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 2), align 8, !tbaa !5
  %707 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %708 = load float, float addrspace(3)* %707, align 4, !tbaa !5
  %709 = fmul contract float %706, %708
  %710 = fsub contract float %705, %709
  store float %710, float addrspace(3)* %694, align 4, !tbaa !5
  %711 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 3), align 4, !tbaa !5
  %712 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %713 = load float, float addrspace(3)* %712, align 4, !tbaa !5
  %714 = fmul contract float %711, %713
  %715 = fsub contract float %710, %714
  store float %715, float addrspace(3)* %694, align 4, !tbaa !5
  %716 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 4), align 16, !tbaa !5
  %717 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %718 = load float, float addrspace(3)* %717, align 4, !tbaa !5
  %719 = fmul contract float %716, %718
  %720 = fsub contract float %715, %719
  store float %720, float addrspace(3)* %694, align 4, !tbaa !5
  %721 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 5), align 4, !tbaa !5
  %722 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %723 = load float, float addrspace(3)* %722, align 4, !tbaa !5
  %724 = fmul contract float %721, %723
  %725 = fsub contract float %720, %724
  store float %725, float addrspace(3)* %694, align 4, !tbaa !5
  %726 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 6), align 8, !tbaa !5
  %727 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %728 = load float, float addrspace(3)* %727, align 4, !tbaa !5
  %729 = fmul contract float %726, %728
  %730 = fsub contract float %725, %729
  store float %730, float addrspace(3)* %694, align 4, !tbaa !5
  %731 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 7), align 4, !tbaa !5
  %732 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %733 = load float, float addrspace(3)* %732, align 4, !tbaa !5
  %734 = fmul contract float %731, %733
  %735 = fsub contract float %730, %734
  store float %735, float addrspace(3)* %694, align 4, !tbaa !5
  %736 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 8), align 16, !tbaa !5
  %737 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %738 = load float, float addrspace(3)* %737, align 4, !tbaa !5
  %739 = fmul contract float %736, %738
  %740 = fsub contract float %735, %739
  store float %740, float addrspace(3)* %694, align 4, !tbaa !5
  %741 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 9), align 4, !tbaa !5
  %742 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %743 = load float, float addrspace(3)* %742, align 4, !tbaa !5
  %744 = fmul contract float %741, %743
  %745 = fsub contract float %740, %744
  store float %745, float addrspace(3)* %694, align 4, !tbaa !5
  %746 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 10), align 8, !tbaa !5
  %747 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %748 = load float, float addrspace(3)* %747, align 4, !tbaa !5
  %749 = fmul contract float %746, %748
  %750 = fsub contract float %745, %749
  store float %750, float addrspace(3)* %694, align 4, !tbaa !5
  %751 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %752 = load float, float addrspace(3)* %751, align 4, !tbaa !5
  %753 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 0), align 16, !tbaa !5
  %754 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %755 = load float, float addrspace(3)* %754, align 4, !tbaa !5
  %756 = fmul contract float %753, %755
  %757 = fsub contract float %752, %756
  store float %757, float addrspace(3)* %751, align 4, !tbaa !5
  %758 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 1), align 4, !tbaa !5
  %759 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %760 = load float, float addrspace(3)* %759, align 4, !tbaa !5
  %761 = fmul contract float %758, %760
  %762 = fsub contract float %757, %761
  store float %762, float addrspace(3)* %751, align 4, !tbaa !5
  %763 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 2), align 8, !tbaa !5
  %764 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %765 = load float, float addrspace(3)* %764, align 4, !tbaa !5
  %766 = fmul contract float %763, %765
  %767 = fsub contract float %762, %766
  store float %767, float addrspace(3)* %751, align 4, !tbaa !5
  %768 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 3), align 4, !tbaa !5
  %769 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %770 = load float, float addrspace(3)* %769, align 4, !tbaa !5
  %771 = fmul contract float %768, %770
  %772 = fsub contract float %767, %771
  store float %772, float addrspace(3)* %751, align 4, !tbaa !5
  %773 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 4), align 16, !tbaa !5
  %774 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %775 = load float, float addrspace(3)* %774, align 4, !tbaa !5
  %776 = fmul contract float %773, %775
  %777 = fsub contract float %772, %776
  store float %777, float addrspace(3)* %751, align 4, !tbaa !5
  %778 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 5), align 4, !tbaa !5
  %779 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %780 = load float, float addrspace(3)* %779, align 4, !tbaa !5
  %781 = fmul contract float %778, %780
  %782 = fsub contract float %777, %781
  store float %782, float addrspace(3)* %751, align 4, !tbaa !5
  %783 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 6), align 8, !tbaa !5
  %784 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %785 = load float, float addrspace(3)* %784, align 4, !tbaa !5
  %786 = fmul contract float %783, %785
  %787 = fsub contract float %782, %786
  store float %787, float addrspace(3)* %751, align 4, !tbaa !5
  %788 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 7), align 4, !tbaa !5
  %789 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %790 = load float, float addrspace(3)* %789, align 4, !tbaa !5
  %791 = fmul contract float %788, %790
  %792 = fsub contract float %787, %791
  store float %792, float addrspace(3)* %751, align 4, !tbaa !5
  %793 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 8), align 16, !tbaa !5
  %794 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %795 = load float, float addrspace(3)* %794, align 4, !tbaa !5
  %796 = fmul contract float %793, %795
  %797 = fsub contract float %792, %796
  store float %797, float addrspace(3)* %751, align 4, !tbaa !5
  %798 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 9), align 4, !tbaa !5
  %799 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %800 = load float, float addrspace(3)* %799, align 4, !tbaa !5
  %801 = fmul contract float %798, %800
  %802 = fsub contract float %797, %801
  store float %802, float addrspace(3)* %751, align 4, !tbaa !5
  %803 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 10), align 8, !tbaa !5
  %804 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %805 = load float, float addrspace(3)* %804, align 4, !tbaa !5
  %806 = fmul contract float %803, %805
  %807 = fsub contract float %802, %806
  store float %807, float addrspace(3)* %751, align 4, !tbaa !5
  %808 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 11), align 4, !tbaa !5
  %809 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %810 = load float, float addrspace(3)* %809, align 4, !tbaa !5
  %811 = fmul contract float %808, %810
  %812 = fsub contract float %807, %811
  store float %812, float addrspace(3)* %751, align 4, !tbaa !5
  %813 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %814 = load float, float addrspace(3)* %813, align 4, !tbaa !5
  %815 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 0), align 16, !tbaa !5
  %816 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %817 = load float, float addrspace(3)* %816, align 4, !tbaa !5
  %818 = fmul contract float %815, %817
  %819 = fsub contract float %814, %818
  store float %819, float addrspace(3)* %813, align 4, !tbaa !5
  %820 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 1), align 4, !tbaa !5
  %821 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %822 = load float, float addrspace(3)* %821, align 4, !tbaa !5
  %823 = fmul contract float %820, %822
  %824 = fsub contract float %819, %823
  store float %824, float addrspace(3)* %813, align 4, !tbaa !5
  %825 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 2), align 8, !tbaa !5
  %826 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %827 = load float, float addrspace(3)* %826, align 4, !tbaa !5
  %828 = fmul contract float %825, %827
  %829 = fsub contract float %824, %828
  store float %829, float addrspace(3)* %813, align 4, !tbaa !5
  %830 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 3), align 4, !tbaa !5
  %831 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %832 = load float, float addrspace(3)* %831, align 4, !tbaa !5
  %833 = fmul contract float %830, %832
  %834 = fsub contract float %829, %833
  store float %834, float addrspace(3)* %813, align 4, !tbaa !5
  %835 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 4), align 16, !tbaa !5
  %836 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %837 = load float, float addrspace(3)* %836, align 4, !tbaa !5
  %838 = fmul contract float %835, %837
  %839 = fsub contract float %834, %838
  store float %839, float addrspace(3)* %813, align 4, !tbaa !5
  %840 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 5), align 4, !tbaa !5
  %841 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %842 = load float, float addrspace(3)* %841, align 4, !tbaa !5
  %843 = fmul contract float %840, %842
  %844 = fsub contract float %839, %843
  store float %844, float addrspace(3)* %813, align 4, !tbaa !5
  %845 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 6), align 8, !tbaa !5
  %846 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %847 = load float, float addrspace(3)* %846, align 4, !tbaa !5
  %848 = fmul contract float %845, %847
  %849 = fsub contract float %844, %848
  store float %849, float addrspace(3)* %813, align 4, !tbaa !5
  %850 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 7), align 4, !tbaa !5
  %851 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %852 = load float, float addrspace(3)* %851, align 4, !tbaa !5
  %853 = fmul contract float %850, %852
  %854 = fsub contract float %849, %853
  store float %854, float addrspace(3)* %813, align 4, !tbaa !5
  %855 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 8), align 16, !tbaa !5
  %856 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %857 = load float, float addrspace(3)* %856, align 4, !tbaa !5
  %858 = fmul contract float %855, %857
  %859 = fsub contract float %854, %858
  store float %859, float addrspace(3)* %813, align 4, !tbaa !5
  %860 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 9), align 4, !tbaa !5
  %861 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %862 = load float, float addrspace(3)* %861, align 4, !tbaa !5
  %863 = fmul contract float %860, %862
  %864 = fsub contract float %859, %863
  store float %864, float addrspace(3)* %813, align 4, !tbaa !5
  %865 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 10), align 8, !tbaa !5
  %866 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %867 = load float, float addrspace(3)* %866, align 4, !tbaa !5
  %868 = fmul contract float %865, %867
  %869 = fsub contract float %864, %868
  store float %869, float addrspace(3)* %813, align 4, !tbaa !5
  %870 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 11), align 4, !tbaa !5
  %871 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %872 = load float, float addrspace(3)* %871, align 4, !tbaa !5
  %873 = fmul contract float %870, %872
  %874 = fsub contract float %869, %873
  store float %874, float addrspace(3)* %813, align 4, !tbaa !5
  %875 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 12), align 16, !tbaa !5
  %876 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %877 = load float, float addrspace(3)* %876, align 4, !tbaa !5
  %878 = fmul contract float %875, %877
  %879 = fsub contract float %874, %878
  store float %879, float addrspace(3)* %813, align 4, !tbaa !5
  %880 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %881 = load float, float addrspace(3)* %880, align 4, !tbaa !5
  %882 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 0), align 16, !tbaa !5
  %883 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %884 = load float, float addrspace(3)* %883, align 4, !tbaa !5
  %885 = fmul contract float %882, %884
  %886 = fsub contract float %881, %885
  store float %886, float addrspace(3)* %880, align 4, !tbaa !5
  %887 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 1), align 4, !tbaa !5
  %888 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %889 = load float, float addrspace(3)* %888, align 4, !tbaa !5
  %890 = fmul contract float %887, %889
  %891 = fsub contract float %886, %890
  store float %891, float addrspace(3)* %880, align 4, !tbaa !5
  %892 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 2), align 8, !tbaa !5
  %893 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %894 = load float, float addrspace(3)* %893, align 4, !tbaa !5
  %895 = fmul contract float %892, %894
  %896 = fsub contract float %891, %895
  store float %896, float addrspace(3)* %880, align 4, !tbaa !5
  %897 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 3), align 4, !tbaa !5
  %898 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %899 = load float, float addrspace(3)* %898, align 4, !tbaa !5
  %900 = fmul contract float %897, %899
  %901 = fsub contract float %896, %900
  store float %901, float addrspace(3)* %880, align 4, !tbaa !5
  %902 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 4), align 16, !tbaa !5
  %903 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %904 = load float, float addrspace(3)* %903, align 4, !tbaa !5
  %905 = fmul contract float %902, %904
  %906 = fsub contract float %901, %905
  store float %906, float addrspace(3)* %880, align 4, !tbaa !5
  %907 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 5), align 4, !tbaa !5
  %908 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %909 = load float, float addrspace(3)* %908, align 4, !tbaa !5
  %910 = fmul contract float %907, %909
  %911 = fsub contract float %906, %910
  store float %911, float addrspace(3)* %880, align 4, !tbaa !5
  %912 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 6), align 8, !tbaa !5
  %913 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %914 = load float, float addrspace(3)* %913, align 4, !tbaa !5
  %915 = fmul contract float %912, %914
  %916 = fsub contract float %911, %915
  store float %916, float addrspace(3)* %880, align 4, !tbaa !5
  %917 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 7), align 4, !tbaa !5
  %918 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %919 = load float, float addrspace(3)* %918, align 4, !tbaa !5
  %920 = fmul contract float %917, %919
  %921 = fsub contract float %916, %920
  store float %921, float addrspace(3)* %880, align 4, !tbaa !5
  %922 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 8), align 16, !tbaa !5
  %923 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %924 = load float, float addrspace(3)* %923, align 4, !tbaa !5
  %925 = fmul contract float %922, %924
  %926 = fsub contract float %921, %925
  store float %926, float addrspace(3)* %880, align 4, !tbaa !5
  %927 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 9), align 4, !tbaa !5
  %928 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %929 = load float, float addrspace(3)* %928, align 4, !tbaa !5
  %930 = fmul contract float %927, %929
  %931 = fsub contract float %926, %930
  store float %931, float addrspace(3)* %880, align 4, !tbaa !5
  %932 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 10), align 8, !tbaa !5
  %933 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %934 = load float, float addrspace(3)* %933, align 4, !tbaa !5
  %935 = fmul contract float %932, %934
  %936 = fsub contract float %931, %935
  store float %936, float addrspace(3)* %880, align 4, !tbaa !5
  %937 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 11), align 4, !tbaa !5
  %938 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %939 = load float, float addrspace(3)* %938, align 4, !tbaa !5
  %940 = fmul contract float %937, %939
  %941 = fsub contract float %936, %940
  store float %941, float addrspace(3)* %880, align 4, !tbaa !5
  %942 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 12), align 16, !tbaa !5
  %943 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %944 = load float, float addrspace(3)* %943, align 4, !tbaa !5
  %945 = fmul contract float %942, %944
  %946 = fsub contract float %941, %945
  store float %946, float addrspace(3)* %880, align 4, !tbaa !5
  %947 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 13), align 4, !tbaa !5
  %948 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %949 = load float, float addrspace(3)* %948, align 4, !tbaa !5
  %950 = fmul contract float %947, %949
  %951 = fsub contract float %946, %950
  store float %951, float addrspace(3)* %880, align 4, !tbaa !5
  %952 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %953 = load float, float addrspace(3)* %952, align 4, !tbaa !5
  %954 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 0), align 16, !tbaa !5
  %955 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %956 = load float, float addrspace(3)* %955, align 4, !tbaa !5
  %957 = fmul contract float %954, %956
  %958 = fsub contract float %953, %957
  store float %958, float addrspace(3)* %952, align 4, !tbaa !5
  %959 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 1), align 4, !tbaa !5
  %960 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %961 = load float, float addrspace(3)* %960, align 4, !tbaa !5
  %962 = fmul contract float %959, %961
  %963 = fsub contract float %958, %962
  store float %963, float addrspace(3)* %952, align 4, !tbaa !5
  %964 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 2), align 8, !tbaa !5
  %965 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %966 = load float, float addrspace(3)* %965, align 4, !tbaa !5
  %967 = fmul contract float %964, %966
  %968 = fsub contract float %963, %967
  store float %968, float addrspace(3)* %952, align 4, !tbaa !5
  %969 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 3), align 4, !tbaa !5
  %970 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %971 = load float, float addrspace(3)* %970, align 4, !tbaa !5
  %972 = fmul contract float %969, %971
  %973 = fsub contract float %968, %972
  store float %973, float addrspace(3)* %952, align 4, !tbaa !5
  %974 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 4), align 16, !tbaa !5
  %975 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %976 = load float, float addrspace(3)* %975, align 4, !tbaa !5
  %977 = fmul contract float %974, %976
  %978 = fsub contract float %973, %977
  store float %978, float addrspace(3)* %952, align 4, !tbaa !5
  %979 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 5), align 4, !tbaa !5
  %980 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %981 = load float, float addrspace(3)* %980, align 4, !tbaa !5
  %982 = fmul contract float %979, %981
  %983 = fsub contract float %978, %982
  store float %983, float addrspace(3)* %952, align 4, !tbaa !5
  %984 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 6), align 8, !tbaa !5
  %985 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %986 = load float, float addrspace(3)* %985, align 4, !tbaa !5
  %987 = fmul contract float %984, %986
  %988 = fsub contract float %983, %987
  store float %988, float addrspace(3)* %952, align 4, !tbaa !5
  %989 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 7), align 4, !tbaa !5
  %990 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %991 = load float, float addrspace(3)* %990, align 4, !tbaa !5
  %992 = fmul contract float %989, %991
  %993 = fsub contract float %988, %992
  store float %993, float addrspace(3)* %952, align 4, !tbaa !5
  %994 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 8), align 16, !tbaa !5
  %995 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %996 = load float, float addrspace(3)* %995, align 4, !tbaa !5
  %997 = fmul contract float %994, %996
  %998 = fsub contract float %993, %997
  store float %998, float addrspace(3)* %952, align 4, !tbaa !5
  %999 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 9), align 4, !tbaa !5
  %1000 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1001 = load float, float addrspace(3)* %1000, align 4, !tbaa !5
  %1002 = fmul contract float %999, %1001
  %1003 = fsub contract float %998, %1002
  store float %1003, float addrspace(3)* %952, align 4, !tbaa !5
  %1004 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 10), align 8, !tbaa !5
  %1005 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1006 = load float, float addrspace(3)* %1005, align 4, !tbaa !5
  %1007 = fmul contract float %1004, %1006
  %1008 = fsub contract float %1003, %1007
  store float %1008, float addrspace(3)* %952, align 4, !tbaa !5
  %1009 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 11), align 4, !tbaa !5
  %1010 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1011 = load float, float addrspace(3)* %1010, align 4, !tbaa !5
  %1012 = fmul contract float %1009, %1011
  %1013 = fsub contract float %1008, %1012
  store float %1013, float addrspace(3)* %952, align 4, !tbaa !5
  %1014 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 12), align 16, !tbaa !5
  %1015 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1016 = load float, float addrspace(3)* %1015, align 4, !tbaa !5
  %1017 = fmul contract float %1014, %1016
  %1018 = fsub contract float %1013, %1017
  store float %1018, float addrspace(3)* %952, align 4, !tbaa !5
  %1019 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 13), align 4, !tbaa !5
  %1020 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1021 = load float, float addrspace(3)* %1020, align 4, !tbaa !5
  %1022 = fmul contract float %1019, %1021
  %1023 = fsub contract float %1018, %1022
  store float %1023, float addrspace(3)* %952, align 4, !tbaa !5
  %1024 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 14), align 8, !tbaa !5
  %1025 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1026 = load float, float addrspace(3)* %1025, align 4, !tbaa !5
  %1027 = fmul contract float %1024, %1026
  %1028 = fsub contract float %1023, %1027
  store float %1028, float addrspace(3)* %952, align 4, !tbaa !5
  br label %1681

1029:                                             ; preds = %391
  %1030 = add nsw i32 %4, -16
  %1031 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 0
  %1032 = load float, float addrspace(3)* %1031, align 16, !tbaa !5
  %1033 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 0), align 16, !tbaa !5
  %1034 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 0
  %1035 = fdiv contract float %1032, %1033
  store float %1035, float addrspace(3)* %1034, align 16, !tbaa !5
  %1036 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1037 = load float, float addrspace(3)* %1036, align 4, !tbaa !5
  %1038 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 1), align 4, !tbaa !5
  %1039 = fmul contract float %1035, %1038
  %1040 = fsub contract float %1037, %1039
  store float %1040, float addrspace(3)* %1036, align 4, !tbaa !5
  %1041 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 1), align 4, !tbaa !5
  %1042 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1043 = fdiv contract float %1040, %1041
  store float %1043, float addrspace(3)* %1042, align 4, !tbaa !5
  %1044 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1045 = load float, float addrspace(3)* %1044, align 8, !tbaa !5
  %1046 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 2), align 8, !tbaa !5
  %1047 = fmul contract float %1035, %1046
  %1048 = fsub contract float %1045, %1047
  store float %1048, float addrspace(3)* %1044, align 8, !tbaa !5
  %1049 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1050 = load float, float addrspace(3)* %1049, align 4, !tbaa !5
  %1051 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 2), align 8, !tbaa !5
  %1052 = fmul contract float %1050, %1051
  %1053 = fsub contract float %1048, %1052
  store float %1053, float addrspace(3)* %1044, align 8, !tbaa !5
  %1054 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 2), align 8, !tbaa !5
  %1055 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1056 = fdiv contract float %1053, %1054
  store float %1056, float addrspace(3)* %1055, align 8, !tbaa !5
  %1057 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1058 = load float, float addrspace(3)* %1057, align 4, !tbaa !5
  %1059 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 3), align 4, !tbaa !5
  %1060 = fmul contract float %1035, %1059
  %1061 = fsub contract float %1058, %1060
  store float %1061, float addrspace(3)* %1057, align 4, !tbaa !5
  %1062 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1063 = load float, float addrspace(3)* %1062, align 4, !tbaa !5
  %1064 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 3), align 4, !tbaa !5
  %1065 = fmul contract float %1063, %1064
  %1066 = fsub contract float %1061, %1065
  store float %1066, float addrspace(3)* %1057, align 4, !tbaa !5
  %1067 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1068 = load float, float addrspace(3)* %1067, align 8, !tbaa !5
  %1069 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 3), align 4, !tbaa !5
  %1070 = fmul contract float %1068, %1069
  %1071 = fsub contract float %1066, %1070
  store float %1071, float addrspace(3)* %1057, align 4, !tbaa !5
  %1072 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 3), align 4, !tbaa !5
  %1073 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1074 = fdiv contract float %1071, %1072
  store float %1074, float addrspace(3)* %1073, align 4, !tbaa !5
  %1075 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1076 = load float, float addrspace(3)* %1075, align 16, !tbaa !5
  %1077 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 4), align 16, !tbaa !5
  %1078 = fmul contract float %1035, %1077
  %1079 = fsub contract float %1076, %1078
  store float %1079, float addrspace(3)* %1075, align 16, !tbaa !5
  %1080 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1081 = load float, float addrspace(3)* %1080, align 4, !tbaa !5
  %1082 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 4), align 16, !tbaa !5
  %1083 = fmul contract float %1081, %1082
  %1084 = fsub contract float %1079, %1083
  store float %1084, float addrspace(3)* %1075, align 16, !tbaa !5
  %1085 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1086 = load float, float addrspace(3)* %1085, align 8, !tbaa !5
  %1087 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 4), align 16, !tbaa !5
  %1088 = fmul contract float %1086, %1087
  %1089 = fsub contract float %1084, %1088
  store float %1089, float addrspace(3)* %1075, align 16, !tbaa !5
  %1090 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1091 = load float, float addrspace(3)* %1090, align 4, !tbaa !5
  %1092 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 4), align 16, !tbaa !5
  %1093 = fmul contract float %1091, %1092
  %1094 = fsub contract float %1089, %1093
  store float %1094, float addrspace(3)* %1075, align 16, !tbaa !5
  %1095 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 4), align 16, !tbaa !5
  %1096 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1097 = fdiv contract float %1094, %1095
  store float %1097, float addrspace(3)* %1096, align 16, !tbaa !5
  %1098 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1099 = load float, float addrspace(3)* %1098, align 4, !tbaa !5
  %1100 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 5), align 4, !tbaa !5
  %1101 = fmul contract float %1035, %1100
  %1102 = fsub contract float %1099, %1101
  store float %1102, float addrspace(3)* %1098, align 4, !tbaa !5
  %1103 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1104 = load float, float addrspace(3)* %1103, align 4, !tbaa !5
  %1105 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 5), align 4, !tbaa !5
  %1106 = fmul contract float %1104, %1105
  %1107 = fsub contract float %1102, %1106
  store float %1107, float addrspace(3)* %1098, align 4, !tbaa !5
  %1108 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1109 = load float, float addrspace(3)* %1108, align 8, !tbaa !5
  %1110 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 5), align 4, !tbaa !5
  %1111 = fmul contract float %1109, %1110
  %1112 = fsub contract float %1107, %1111
  store float %1112, float addrspace(3)* %1098, align 4, !tbaa !5
  %1113 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1114 = load float, float addrspace(3)* %1113, align 4, !tbaa !5
  %1115 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 5), align 4, !tbaa !5
  %1116 = fmul contract float %1114, %1115
  %1117 = fsub contract float %1112, %1116
  store float %1117, float addrspace(3)* %1098, align 4, !tbaa !5
  %1118 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1119 = load float, float addrspace(3)* %1118, align 16, !tbaa !5
  %1120 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 5), align 4, !tbaa !5
  %1121 = fmul contract float %1119, %1120
  %1122 = fsub contract float %1117, %1121
  store float %1122, float addrspace(3)* %1098, align 4, !tbaa !5
  %1123 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 5), align 4, !tbaa !5
  %1124 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1125 = fdiv contract float %1122, %1123
  store float %1125, float addrspace(3)* %1124, align 4, !tbaa !5
  %1126 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1127 = load float, float addrspace(3)* %1126, align 8, !tbaa !5
  %1128 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 6), align 8, !tbaa !5
  %1129 = fmul contract float %1035, %1128
  %1130 = fsub contract float %1127, %1129
  store float %1130, float addrspace(3)* %1126, align 8, !tbaa !5
  %1131 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1132 = load float, float addrspace(3)* %1131, align 4, !tbaa !5
  %1133 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 6), align 8, !tbaa !5
  %1134 = fmul contract float %1132, %1133
  %1135 = fsub contract float %1130, %1134
  store float %1135, float addrspace(3)* %1126, align 8, !tbaa !5
  %1136 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1137 = load float, float addrspace(3)* %1136, align 8, !tbaa !5
  %1138 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 6), align 8, !tbaa !5
  %1139 = fmul contract float %1137, %1138
  %1140 = fsub contract float %1135, %1139
  store float %1140, float addrspace(3)* %1126, align 8, !tbaa !5
  %1141 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1142 = load float, float addrspace(3)* %1141, align 4, !tbaa !5
  %1143 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 6), align 8, !tbaa !5
  %1144 = fmul contract float %1142, %1143
  %1145 = fsub contract float %1140, %1144
  store float %1145, float addrspace(3)* %1126, align 8, !tbaa !5
  %1146 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1147 = load float, float addrspace(3)* %1146, align 16, !tbaa !5
  %1148 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 6), align 8, !tbaa !5
  %1149 = fmul contract float %1147, %1148
  %1150 = fsub contract float %1145, %1149
  store float %1150, float addrspace(3)* %1126, align 8, !tbaa !5
  %1151 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1152 = load float, float addrspace(3)* %1151, align 4, !tbaa !5
  %1153 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 6), align 8, !tbaa !5
  %1154 = fmul contract float %1152, %1153
  %1155 = fsub contract float %1150, %1154
  store float %1155, float addrspace(3)* %1126, align 8, !tbaa !5
  %1156 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 6), align 8, !tbaa !5
  %1157 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1158 = fdiv contract float %1155, %1156
  store float %1158, float addrspace(3)* %1157, align 8, !tbaa !5
  %1159 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1160 = load float, float addrspace(3)* %1159, align 4, !tbaa !5
  %1161 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 7), align 4, !tbaa !5
  %1162 = fmul contract float %1035, %1161
  %1163 = fsub contract float %1160, %1162
  store float %1163, float addrspace(3)* %1159, align 4, !tbaa !5
  %1164 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1165 = load float, float addrspace(3)* %1164, align 4, !tbaa !5
  %1166 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 7), align 4, !tbaa !5
  %1167 = fmul contract float %1165, %1166
  %1168 = fsub contract float %1163, %1167
  store float %1168, float addrspace(3)* %1159, align 4, !tbaa !5
  %1169 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1170 = load float, float addrspace(3)* %1169, align 8, !tbaa !5
  %1171 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 7), align 4, !tbaa !5
  %1172 = fmul contract float %1170, %1171
  %1173 = fsub contract float %1168, %1172
  store float %1173, float addrspace(3)* %1159, align 4, !tbaa !5
  %1174 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1175 = load float, float addrspace(3)* %1174, align 4, !tbaa !5
  %1176 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 7), align 4, !tbaa !5
  %1177 = fmul contract float %1175, %1176
  %1178 = fsub contract float %1173, %1177
  store float %1178, float addrspace(3)* %1159, align 4, !tbaa !5
  %1179 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1180 = load float, float addrspace(3)* %1179, align 16, !tbaa !5
  %1181 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 7), align 4, !tbaa !5
  %1182 = fmul contract float %1180, %1181
  %1183 = fsub contract float %1178, %1182
  store float %1183, float addrspace(3)* %1159, align 4, !tbaa !5
  %1184 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1185 = load float, float addrspace(3)* %1184, align 4, !tbaa !5
  %1186 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 7), align 4, !tbaa !5
  %1187 = fmul contract float %1185, %1186
  %1188 = fsub contract float %1183, %1187
  store float %1188, float addrspace(3)* %1159, align 4, !tbaa !5
  %1189 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1190 = load float, float addrspace(3)* %1189, align 8, !tbaa !5
  %1191 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 7), align 4, !tbaa !5
  %1192 = fmul contract float %1190, %1191
  %1193 = fsub contract float %1188, %1192
  store float %1193, float addrspace(3)* %1159, align 4, !tbaa !5
  %1194 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 7), align 4, !tbaa !5
  %1195 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1196 = fdiv contract float %1193, %1194
  store float %1196, float addrspace(3)* %1195, align 4, !tbaa !5
  %1197 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1198 = load float, float addrspace(3)* %1197, align 16, !tbaa !5
  %1199 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 8), align 16, !tbaa !5
  %1200 = fmul contract float %1035, %1199
  %1201 = fsub contract float %1198, %1200
  store float %1201, float addrspace(3)* %1197, align 16, !tbaa !5
  %1202 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1203 = load float, float addrspace(3)* %1202, align 4, !tbaa !5
  %1204 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 8), align 16, !tbaa !5
  %1205 = fmul contract float %1203, %1204
  %1206 = fsub contract float %1201, %1205
  store float %1206, float addrspace(3)* %1197, align 16, !tbaa !5
  %1207 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1208 = load float, float addrspace(3)* %1207, align 8, !tbaa !5
  %1209 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 8), align 16, !tbaa !5
  %1210 = fmul contract float %1208, %1209
  %1211 = fsub contract float %1206, %1210
  store float %1211, float addrspace(3)* %1197, align 16, !tbaa !5
  %1212 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1213 = load float, float addrspace(3)* %1212, align 4, !tbaa !5
  %1214 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 8), align 16, !tbaa !5
  %1215 = fmul contract float %1213, %1214
  %1216 = fsub contract float %1211, %1215
  store float %1216, float addrspace(3)* %1197, align 16, !tbaa !5
  %1217 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1218 = load float, float addrspace(3)* %1217, align 16, !tbaa !5
  %1219 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 8), align 16, !tbaa !5
  %1220 = fmul contract float %1218, %1219
  %1221 = fsub contract float %1216, %1220
  store float %1221, float addrspace(3)* %1197, align 16, !tbaa !5
  %1222 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1223 = load float, float addrspace(3)* %1222, align 4, !tbaa !5
  %1224 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 8), align 16, !tbaa !5
  %1225 = fmul contract float %1223, %1224
  %1226 = fsub contract float %1221, %1225
  store float %1226, float addrspace(3)* %1197, align 16, !tbaa !5
  %1227 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1228 = load float, float addrspace(3)* %1227, align 8, !tbaa !5
  %1229 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 8), align 16, !tbaa !5
  %1230 = fmul contract float %1228, %1229
  %1231 = fsub contract float %1226, %1230
  store float %1231, float addrspace(3)* %1197, align 16, !tbaa !5
  %1232 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1233 = load float, float addrspace(3)* %1232, align 4, !tbaa !5
  %1234 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 8), align 16, !tbaa !5
  %1235 = fmul contract float %1233, %1234
  %1236 = fsub contract float %1231, %1235
  store float %1236, float addrspace(3)* %1197, align 16, !tbaa !5
  %1237 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 8), align 16, !tbaa !5
  %1238 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1239 = fdiv contract float %1236, %1237
  store float %1239, float addrspace(3)* %1238, align 16, !tbaa !5
  %1240 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1241 = load float, float addrspace(3)* %1240, align 4, !tbaa !5
  %1242 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 9), align 4, !tbaa !5
  %1243 = fmul contract float %1035, %1242
  %1244 = fsub contract float %1241, %1243
  store float %1244, float addrspace(3)* %1240, align 4, !tbaa !5
  %1245 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1246 = load float, float addrspace(3)* %1245, align 4, !tbaa !5
  %1247 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 9), align 4, !tbaa !5
  %1248 = fmul contract float %1246, %1247
  %1249 = fsub contract float %1244, %1248
  store float %1249, float addrspace(3)* %1240, align 4, !tbaa !5
  %1250 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1251 = load float, float addrspace(3)* %1250, align 8, !tbaa !5
  %1252 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 9), align 4, !tbaa !5
  %1253 = fmul contract float %1251, %1252
  %1254 = fsub contract float %1249, %1253
  store float %1254, float addrspace(3)* %1240, align 4, !tbaa !5
  %1255 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1256 = load float, float addrspace(3)* %1255, align 4, !tbaa !5
  %1257 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 9), align 4, !tbaa !5
  %1258 = fmul contract float %1256, %1257
  %1259 = fsub contract float %1254, %1258
  store float %1259, float addrspace(3)* %1240, align 4, !tbaa !5
  %1260 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1261 = load float, float addrspace(3)* %1260, align 16, !tbaa !5
  %1262 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 9), align 4, !tbaa !5
  %1263 = fmul contract float %1261, %1262
  %1264 = fsub contract float %1259, %1263
  store float %1264, float addrspace(3)* %1240, align 4, !tbaa !5
  %1265 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1266 = load float, float addrspace(3)* %1265, align 4, !tbaa !5
  %1267 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 9), align 4, !tbaa !5
  %1268 = fmul contract float %1266, %1267
  %1269 = fsub contract float %1264, %1268
  store float %1269, float addrspace(3)* %1240, align 4, !tbaa !5
  %1270 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1271 = load float, float addrspace(3)* %1270, align 8, !tbaa !5
  %1272 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 9), align 4, !tbaa !5
  %1273 = fmul contract float %1271, %1272
  %1274 = fsub contract float %1269, %1273
  store float %1274, float addrspace(3)* %1240, align 4, !tbaa !5
  %1275 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1276 = load float, float addrspace(3)* %1275, align 4, !tbaa !5
  %1277 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 9), align 4, !tbaa !5
  %1278 = fmul contract float %1276, %1277
  %1279 = fsub contract float %1274, %1278
  store float %1279, float addrspace(3)* %1240, align 4, !tbaa !5
  %1280 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1281 = load float, float addrspace(3)* %1280, align 16, !tbaa !5
  %1282 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 9), align 4, !tbaa !5
  %1283 = fmul contract float %1281, %1282
  %1284 = fsub contract float %1279, %1283
  store float %1284, float addrspace(3)* %1240, align 4, !tbaa !5
  %1285 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 9), align 4, !tbaa !5
  %1286 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1287 = fdiv contract float %1284, %1285
  store float %1287, float addrspace(3)* %1286, align 4, !tbaa !5
  %1288 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 10
  %1289 = load float, float addrspace(3)* %1288, align 8, !tbaa !5
  %1290 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 10), align 8, !tbaa !5
  %1291 = fmul contract float %1035, %1290
  %1292 = fsub contract float %1289, %1291
  store float %1292, float addrspace(3)* %1288, align 8, !tbaa !5
  %1293 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1294 = load float, float addrspace(3)* %1293, align 4, !tbaa !5
  %1295 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 10), align 8, !tbaa !5
  %1296 = fmul contract float %1294, %1295
  %1297 = fsub contract float %1292, %1296
  store float %1297, float addrspace(3)* %1288, align 8, !tbaa !5
  %1298 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1299 = load float, float addrspace(3)* %1298, align 8, !tbaa !5
  %1300 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 10), align 8, !tbaa !5
  %1301 = fmul contract float %1299, %1300
  %1302 = fsub contract float %1297, %1301
  store float %1302, float addrspace(3)* %1288, align 8, !tbaa !5
  %1303 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1304 = load float, float addrspace(3)* %1303, align 4, !tbaa !5
  %1305 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 10), align 8, !tbaa !5
  %1306 = fmul contract float %1304, %1305
  %1307 = fsub contract float %1302, %1306
  store float %1307, float addrspace(3)* %1288, align 8, !tbaa !5
  %1308 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1309 = load float, float addrspace(3)* %1308, align 16, !tbaa !5
  %1310 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 10), align 8, !tbaa !5
  %1311 = fmul contract float %1309, %1310
  %1312 = fsub contract float %1307, %1311
  store float %1312, float addrspace(3)* %1288, align 8, !tbaa !5
  %1313 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1314 = load float, float addrspace(3)* %1313, align 4, !tbaa !5
  %1315 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 10), align 8, !tbaa !5
  %1316 = fmul contract float %1314, %1315
  %1317 = fsub contract float %1312, %1316
  store float %1317, float addrspace(3)* %1288, align 8, !tbaa !5
  %1318 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1319 = load float, float addrspace(3)* %1318, align 8, !tbaa !5
  %1320 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 10), align 8, !tbaa !5
  %1321 = fmul contract float %1319, %1320
  %1322 = fsub contract float %1317, %1321
  store float %1322, float addrspace(3)* %1288, align 8, !tbaa !5
  %1323 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1324 = load float, float addrspace(3)* %1323, align 4, !tbaa !5
  %1325 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 10), align 8, !tbaa !5
  %1326 = fmul contract float %1324, %1325
  %1327 = fsub contract float %1322, %1326
  store float %1327, float addrspace(3)* %1288, align 8, !tbaa !5
  %1328 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1329 = load float, float addrspace(3)* %1328, align 16, !tbaa !5
  %1330 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 10), align 8, !tbaa !5
  %1331 = fmul contract float %1329, %1330
  %1332 = fsub contract float %1327, %1331
  store float %1332, float addrspace(3)* %1288, align 8, !tbaa !5
  %1333 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1334 = load float, float addrspace(3)* %1333, align 4, !tbaa !5
  %1335 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 10), align 8, !tbaa !5
  %1336 = fmul contract float %1334, %1335
  %1337 = fsub contract float %1332, %1336
  store float %1337, float addrspace(3)* %1288, align 8, !tbaa !5
  %1338 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 10), align 8, !tbaa !5
  %1339 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 10
  %1340 = fdiv contract float %1337, %1338
  store float %1340, float addrspace(3)* %1339, align 8, !tbaa !5
  %1341 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 11
  %1342 = load float, float addrspace(3)* %1341, align 4, !tbaa !5
  %1343 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 11), align 4, !tbaa !5
  %1344 = fmul contract float %1035, %1343
  %1345 = fsub contract float %1342, %1344
  store float %1345, float addrspace(3)* %1341, align 4, !tbaa !5
  %1346 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1347 = load float, float addrspace(3)* %1346, align 4, !tbaa !5
  %1348 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 11), align 4, !tbaa !5
  %1349 = fmul contract float %1347, %1348
  %1350 = fsub contract float %1345, %1349
  store float %1350, float addrspace(3)* %1341, align 4, !tbaa !5
  %1351 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1352 = load float, float addrspace(3)* %1351, align 8, !tbaa !5
  %1353 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 11), align 4, !tbaa !5
  %1354 = fmul contract float %1352, %1353
  %1355 = fsub contract float %1350, %1354
  store float %1355, float addrspace(3)* %1341, align 4, !tbaa !5
  %1356 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1357 = load float, float addrspace(3)* %1356, align 4, !tbaa !5
  %1358 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 11), align 4, !tbaa !5
  %1359 = fmul contract float %1357, %1358
  %1360 = fsub contract float %1355, %1359
  store float %1360, float addrspace(3)* %1341, align 4, !tbaa !5
  %1361 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1362 = load float, float addrspace(3)* %1361, align 16, !tbaa !5
  %1363 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 11), align 4, !tbaa !5
  %1364 = fmul contract float %1362, %1363
  %1365 = fsub contract float %1360, %1364
  store float %1365, float addrspace(3)* %1341, align 4, !tbaa !5
  %1366 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1367 = load float, float addrspace(3)* %1366, align 4, !tbaa !5
  %1368 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 11), align 4, !tbaa !5
  %1369 = fmul contract float %1367, %1368
  %1370 = fsub contract float %1365, %1369
  store float %1370, float addrspace(3)* %1341, align 4, !tbaa !5
  %1371 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1372 = load float, float addrspace(3)* %1371, align 8, !tbaa !5
  %1373 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 11), align 4, !tbaa !5
  %1374 = fmul contract float %1372, %1373
  %1375 = fsub contract float %1370, %1374
  store float %1375, float addrspace(3)* %1341, align 4, !tbaa !5
  %1376 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1377 = load float, float addrspace(3)* %1376, align 4, !tbaa !5
  %1378 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 11), align 4, !tbaa !5
  %1379 = fmul contract float %1377, %1378
  %1380 = fsub contract float %1375, %1379
  store float %1380, float addrspace(3)* %1341, align 4, !tbaa !5
  %1381 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1382 = load float, float addrspace(3)* %1381, align 16, !tbaa !5
  %1383 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 11), align 4, !tbaa !5
  %1384 = fmul contract float %1382, %1383
  %1385 = fsub contract float %1380, %1384
  store float %1385, float addrspace(3)* %1341, align 4, !tbaa !5
  %1386 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1387 = load float, float addrspace(3)* %1386, align 4, !tbaa !5
  %1388 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 11), align 4, !tbaa !5
  %1389 = fmul contract float %1387, %1388
  %1390 = fsub contract float %1385, %1389
  store float %1390, float addrspace(3)* %1341, align 4, !tbaa !5
  %1391 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 10
  %1392 = load float, float addrspace(3)* %1391, align 8, !tbaa !5
  %1393 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 11), align 4, !tbaa !5
  %1394 = fmul contract float %1392, %1393
  %1395 = fsub contract float %1390, %1394
  store float %1395, float addrspace(3)* %1341, align 4, !tbaa !5
  %1396 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 11), align 4, !tbaa !5
  %1397 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 11
  %1398 = fdiv contract float %1395, %1396
  store float %1398, float addrspace(3)* %1397, align 4, !tbaa !5
  %1399 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 12
  %1400 = load float, float addrspace(3)* %1399, align 16, !tbaa !5
  %1401 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 12), align 16, !tbaa !5
  %1402 = fmul contract float %1035, %1401
  %1403 = fsub contract float %1400, %1402
  store float %1403, float addrspace(3)* %1399, align 16, !tbaa !5
  %1404 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1405 = load float, float addrspace(3)* %1404, align 4, !tbaa !5
  %1406 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 12), align 16, !tbaa !5
  %1407 = fmul contract float %1405, %1406
  %1408 = fsub contract float %1403, %1407
  store float %1408, float addrspace(3)* %1399, align 16, !tbaa !5
  %1409 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1410 = load float, float addrspace(3)* %1409, align 8, !tbaa !5
  %1411 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 12), align 16, !tbaa !5
  %1412 = fmul contract float %1410, %1411
  %1413 = fsub contract float %1408, %1412
  store float %1413, float addrspace(3)* %1399, align 16, !tbaa !5
  %1414 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1415 = load float, float addrspace(3)* %1414, align 4, !tbaa !5
  %1416 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 12), align 16, !tbaa !5
  %1417 = fmul contract float %1415, %1416
  %1418 = fsub contract float %1413, %1417
  store float %1418, float addrspace(3)* %1399, align 16, !tbaa !5
  %1419 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1420 = load float, float addrspace(3)* %1419, align 16, !tbaa !5
  %1421 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 12), align 16, !tbaa !5
  %1422 = fmul contract float %1420, %1421
  %1423 = fsub contract float %1418, %1422
  store float %1423, float addrspace(3)* %1399, align 16, !tbaa !5
  %1424 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1425 = load float, float addrspace(3)* %1424, align 4, !tbaa !5
  %1426 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 12), align 16, !tbaa !5
  %1427 = fmul contract float %1425, %1426
  %1428 = fsub contract float %1423, %1427
  store float %1428, float addrspace(3)* %1399, align 16, !tbaa !5
  %1429 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1430 = load float, float addrspace(3)* %1429, align 8, !tbaa !5
  %1431 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 12), align 16, !tbaa !5
  %1432 = fmul contract float %1430, %1431
  %1433 = fsub contract float %1428, %1432
  store float %1433, float addrspace(3)* %1399, align 16, !tbaa !5
  %1434 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1435 = load float, float addrspace(3)* %1434, align 4, !tbaa !5
  %1436 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 12), align 16, !tbaa !5
  %1437 = fmul contract float %1435, %1436
  %1438 = fsub contract float %1433, %1437
  store float %1438, float addrspace(3)* %1399, align 16, !tbaa !5
  %1439 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1440 = load float, float addrspace(3)* %1439, align 16, !tbaa !5
  %1441 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 12), align 16, !tbaa !5
  %1442 = fmul contract float %1440, %1441
  %1443 = fsub contract float %1438, %1442
  store float %1443, float addrspace(3)* %1399, align 16, !tbaa !5
  %1444 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1445 = load float, float addrspace(3)* %1444, align 4, !tbaa !5
  %1446 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 12), align 16, !tbaa !5
  %1447 = fmul contract float %1445, %1446
  %1448 = fsub contract float %1443, %1447
  store float %1448, float addrspace(3)* %1399, align 16, !tbaa !5
  %1449 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 10
  %1450 = load float, float addrspace(3)* %1449, align 8, !tbaa !5
  %1451 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 12), align 16, !tbaa !5
  %1452 = fmul contract float %1450, %1451
  %1453 = fsub contract float %1448, %1452
  store float %1453, float addrspace(3)* %1399, align 16, !tbaa !5
  %1454 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 11
  %1455 = load float, float addrspace(3)* %1454, align 4, !tbaa !5
  %1456 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 12), align 16, !tbaa !5
  %1457 = fmul contract float %1455, %1456
  %1458 = fsub contract float %1453, %1457
  store float %1458, float addrspace(3)* %1399, align 16, !tbaa !5
  %1459 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 12), align 16, !tbaa !5
  %1460 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 12
  %1461 = fdiv contract float %1458, %1459
  store float %1461, float addrspace(3)* %1460, align 16, !tbaa !5
  %1462 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 13
  %1463 = load float, float addrspace(3)* %1462, align 4, !tbaa !5
  %1464 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 13), align 4, !tbaa !5
  %1465 = fmul contract float %1035, %1464
  %1466 = fsub contract float %1463, %1465
  store float %1466, float addrspace(3)* %1462, align 4, !tbaa !5
  %1467 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1468 = load float, float addrspace(3)* %1467, align 4, !tbaa !5
  %1469 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 13), align 4, !tbaa !5
  %1470 = fmul contract float %1468, %1469
  %1471 = fsub contract float %1466, %1470
  store float %1471, float addrspace(3)* %1462, align 4, !tbaa !5
  %1472 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1473 = load float, float addrspace(3)* %1472, align 8, !tbaa !5
  %1474 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 13), align 4, !tbaa !5
  %1475 = fmul contract float %1473, %1474
  %1476 = fsub contract float %1471, %1475
  store float %1476, float addrspace(3)* %1462, align 4, !tbaa !5
  %1477 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1478 = load float, float addrspace(3)* %1477, align 4, !tbaa !5
  %1479 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 13), align 4, !tbaa !5
  %1480 = fmul contract float %1478, %1479
  %1481 = fsub contract float %1476, %1480
  store float %1481, float addrspace(3)* %1462, align 4, !tbaa !5
  %1482 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1483 = load float, float addrspace(3)* %1482, align 16, !tbaa !5
  %1484 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 13), align 4, !tbaa !5
  %1485 = fmul contract float %1483, %1484
  %1486 = fsub contract float %1481, %1485
  store float %1486, float addrspace(3)* %1462, align 4, !tbaa !5
  %1487 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1488 = load float, float addrspace(3)* %1487, align 4, !tbaa !5
  %1489 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 13), align 4, !tbaa !5
  %1490 = fmul contract float %1488, %1489
  %1491 = fsub contract float %1486, %1490
  store float %1491, float addrspace(3)* %1462, align 4, !tbaa !5
  %1492 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1493 = load float, float addrspace(3)* %1492, align 8, !tbaa !5
  %1494 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 13), align 4, !tbaa !5
  %1495 = fmul contract float %1493, %1494
  %1496 = fsub contract float %1491, %1495
  store float %1496, float addrspace(3)* %1462, align 4, !tbaa !5
  %1497 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1498 = load float, float addrspace(3)* %1497, align 4, !tbaa !5
  %1499 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 13), align 4, !tbaa !5
  %1500 = fmul contract float %1498, %1499
  %1501 = fsub contract float %1496, %1500
  store float %1501, float addrspace(3)* %1462, align 4, !tbaa !5
  %1502 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1503 = load float, float addrspace(3)* %1502, align 16, !tbaa !5
  %1504 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 13), align 4, !tbaa !5
  %1505 = fmul contract float %1503, %1504
  %1506 = fsub contract float %1501, %1505
  store float %1506, float addrspace(3)* %1462, align 4, !tbaa !5
  %1507 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1508 = load float, float addrspace(3)* %1507, align 4, !tbaa !5
  %1509 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 13), align 4, !tbaa !5
  %1510 = fmul contract float %1508, %1509
  %1511 = fsub contract float %1506, %1510
  store float %1511, float addrspace(3)* %1462, align 4, !tbaa !5
  %1512 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 10
  %1513 = load float, float addrspace(3)* %1512, align 8, !tbaa !5
  %1514 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 13), align 4, !tbaa !5
  %1515 = fmul contract float %1513, %1514
  %1516 = fsub contract float %1511, %1515
  store float %1516, float addrspace(3)* %1462, align 4, !tbaa !5
  %1517 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 11
  %1518 = load float, float addrspace(3)* %1517, align 4, !tbaa !5
  %1519 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 13), align 4, !tbaa !5
  %1520 = fmul contract float %1518, %1519
  %1521 = fsub contract float %1516, %1520
  store float %1521, float addrspace(3)* %1462, align 4, !tbaa !5
  %1522 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 12
  %1523 = load float, float addrspace(3)* %1522, align 16, !tbaa !5
  %1524 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 13), align 4, !tbaa !5
  %1525 = fmul contract float %1523, %1524
  %1526 = fsub contract float %1521, %1525
  store float %1526, float addrspace(3)* %1462, align 4, !tbaa !5
  %1527 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 13), align 4, !tbaa !5
  %1528 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 13
  %1529 = fdiv contract float %1526, %1527
  store float %1529, float addrspace(3)* %1528, align 4, !tbaa !5
  %1530 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 14
  %1531 = load float, float addrspace(3)* %1530, align 8, !tbaa !5
  %1532 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 14), align 8, !tbaa !5
  %1533 = fmul contract float %1035, %1532
  %1534 = fsub contract float %1531, %1533
  store float %1534, float addrspace(3)* %1530, align 8, !tbaa !5
  %1535 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1536 = load float, float addrspace(3)* %1535, align 4, !tbaa !5
  %1537 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 14), align 8, !tbaa !5
  %1538 = fmul contract float %1536, %1537
  %1539 = fsub contract float %1534, %1538
  store float %1539, float addrspace(3)* %1530, align 8, !tbaa !5
  %1540 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1541 = load float, float addrspace(3)* %1540, align 8, !tbaa !5
  %1542 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 14), align 8, !tbaa !5
  %1543 = fmul contract float %1541, %1542
  %1544 = fsub contract float %1539, %1543
  store float %1544, float addrspace(3)* %1530, align 8, !tbaa !5
  %1545 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1546 = load float, float addrspace(3)* %1545, align 4, !tbaa !5
  %1547 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 14), align 8, !tbaa !5
  %1548 = fmul contract float %1546, %1547
  %1549 = fsub contract float %1544, %1548
  store float %1549, float addrspace(3)* %1530, align 8, !tbaa !5
  %1550 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1551 = load float, float addrspace(3)* %1550, align 16, !tbaa !5
  %1552 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 14), align 8, !tbaa !5
  %1553 = fmul contract float %1551, %1552
  %1554 = fsub contract float %1549, %1553
  store float %1554, float addrspace(3)* %1530, align 8, !tbaa !5
  %1555 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1556 = load float, float addrspace(3)* %1555, align 4, !tbaa !5
  %1557 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 14), align 8, !tbaa !5
  %1558 = fmul contract float %1556, %1557
  %1559 = fsub contract float %1554, %1558
  store float %1559, float addrspace(3)* %1530, align 8, !tbaa !5
  %1560 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1561 = load float, float addrspace(3)* %1560, align 8, !tbaa !5
  %1562 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 14), align 8, !tbaa !5
  %1563 = fmul contract float %1561, %1562
  %1564 = fsub contract float %1559, %1563
  store float %1564, float addrspace(3)* %1530, align 8, !tbaa !5
  %1565 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1566 = load float, float addrspace(3)* %1565, align 4, !tbaa !5
  %1567 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 14), align 8, !tbaa !5
  %1568 = fmul contract float %1566, %1567
  %1569 = fsub contract float %1564, %1568
  store float %1569, float addrspace(3)* %1530, align 8, !tbaa !5
  %1570 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1571 = load float, float addrspace(3)* %1570, align 16, !tbaa !5
  %1572 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 14), align 8, !tbaa !5
  %1573 = fmul contract float %1571, %1572
  %1574 = fsub contract float %1569, %1573
  store float %1574, float addrspace(3)* %1530, align 8, !tbaa !5
  %1575 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1576 = load float, float addrspace(3)* %1575, align 4, !tbaa !5
  %1577 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 14), align 8, !tbaa !5
  %1578 = fmul contract float %1576, %1577
  %1579 = fsub contract float %1574, %1578
  store float %1579, float addrspace(3)* %1530, align 8, !tbaa !5
  %1580 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 10
  %1581 = load float, float addrspace(3)* %1580, align 8, !tbaa !5
  %1582 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 14), align 8, !tbaa !5
  %1583 = fmul contract float %1581, %1582
  %1584 = fsub contract float %1579, %1583
  store float %1584, float addrspace(3)* %1530, align 8, !tbaa !5
  %1585 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 11
  %1586 = load float, float addrspace(3)* %1585, align 4, !tbaa !5
  %1587 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 14), align 8, !tbaa !5
  %1588 = fmul contract float %1586, %1587
  %1589 = fsub contract float %1584, %1588
  store float %1589, float addrspace(3)* %1530, align 8, !tbaa !5
  %1590 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 12
  %1591 = load float, float addrspace(3)* %1590, align 16, !tbaa !5
  %1592 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 14), align 8, !tbaa !5
  %1593 = fmul contract float %1591, %1592
  %1594 = fsub contract float %1589, %1593
  store float %1594, float addrspace(3)* %1530, align 8, !tbaa !5
  %1595 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 13
  %1596 = load float, float addrspace(3)* %1595, align 4, !tbaa !5
  %1597 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 14), align 8, !tbaa !5
  %1598 = fmul contract float %1596, %1597
  %1599 = fsub contract float %1594, %1598
  store float %1599, float addrspace(3)* %1530, align 8, !tbaa !5
  %1600 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 14), align 8, !tbaa !5
  %1601 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 14
  %1602 = fdiv contract float %1599, %1600
  store float %1602, float addrspace(3)* %1601, align 8, !tbaa !5
  %1603 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 15
  %1604 = load float, float addrspace(3)* %1603, align 4, !tbaa !5
  %1605 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 15), align 4, !tbaa !5
  %1606 = fmul contract float %1035, %1605
  %1607 = fsub contract float %1604, %1606
  store float %1607, float addrspace(3)* %1603, align 4, !tbaa !5
  %1608 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 1
  %1609 = load float, float addrspace(3)* %1608, align 4, !tbaa !5
  %1610 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 15), align 4, !tbaa !5
  %1611 = fmul contract float %1609, %1610
  %1612 = fsub contract float %1607, %1611
  store float %1612, float addrspace(3)* %1603, align 4, !tbaa !5
  %1613 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 2
  %1614 = load float, float addrspace(3)* %1613, align 8, !tbaa !5
  %1615 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 15), align 4, !tbaa !5
  %1616 = fmul contract float %1614, %1615
  %1617 = fsub contract float %1612, %1616
  store float %1617, float addrspace(3)* %1603, align 4, !tbaa !5
  %1618 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 3
  %1619 = load float, float addrspace(3)* %1618, align 4, !tbaa !5
  %1620 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 15), align 4, !tbaa !5
  %1621 = fmul contract float %1619, %1620
  %1622 = fsub contract float %1617, %1621
  store float %1622, float addrspace(3)* %1603, align 4, !tbaa !5
  %1623 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 4
  %1624 = load float, float addrspace(3)* %1623, align 16, !tbaa !5
  %1625 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 15), align 4, !tbaa !5
  %1626 = fmul contract float %1624, %1625
  %1627 = fsub contract float %1622, %1626
  store float %1627, float addrspace(3)* %1603, align 4, !tbaa !5
  %1628 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 5
  %1629 = load float, float addrspace(3)* %1628, align 4, !tbaa !5
  %1630 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 15), align 4, !tbaa !5
  %1631 = fmul contract float %1629, %1630
  %1632 = fsub contract float %1627, %1631
  store float %1632, float addrspace(3)* %1603, align 4, !tbaa !5
  %1633 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 6
  %1634 = load float, float addrspace(3)* %1633, align 8, !tbaa !5
  %1635 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 15), align 4, !tbaa !5
  %1636 = fmul contract float %1634, %1635
  %1637 = fsub contract float %1632, %1636
  store float %1637, float addrspace(3)* %1603, align 4, !tbaa !5
  %1638 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 7
  %1639 = load float, float addrspace(3)* %1638, align 4, !tbaa !5
  %1640 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 15), align 4, !tbaa !5
  %1641 = fmul contract float %1639, %1640
  %1642 = fsub contract float %1637, %1641
  store float %1642, float addrspace(3)* %1603, align 4, !tbaa !5
  %1643 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 8
  %1644 = load float, float addrspace(3)* %1643, align 16, !tbaa !5
  %1645 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 15), align 4, !tbaa !5
  %1646 = fmul contract float %1644, %1645
  %1647 = fsub contract float %1642, %1646
  store float %1647, float addrspace(3)* %1603, align 4, !tbaa !5
  %1648 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 9
  %1649 = load float, float addrspace(3)* %1648, align 4, !tbaa !5
  %1650 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 15), align 4, !tbaa !5
  %1651 = fmul contract float %1649, %1650
  %1652 = fsub contract float %1647, %1651
  store float %1652, float addrspace(3)* %1603, align 4, !tbaa !5
  %1653 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 10
  %1654 = load float, float addrspace(3)* %1653, align 8, !tbaa !5
  %1655 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 15), align 4, !tbaa !5
  %1656 = fmul contract float %1654, %1655
  %1657 = fsub contract float %1652, %1656
  store float %1657, float addrspace(3)* %1603, align 4, !tbaa !5
  %1658 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 11
  %1659 = load float, float addrspace(3)* %1658, align 4, !tbaa !5
  %1660 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 15), align 4, !tbaa !5
  %1661 = fmul contract float %1659, %1660
  %1662 = fsub contract float %1657, %1661
  store float %1662, float addrspace(3)* %1603, align 4, !tbaa !5
  %1663 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 12
  %1664 = load float, float addrspace(3)* %1663, align 16, !tbaa !5
  %1665 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 15), align 4, !tbaa !5
  %1666 = fmul contract float %1664, %1665
  %1667 = fsub contract float %1662, %1666
  store float %1667, float addrspace(3)* %1603, align 4, !tbaa !5
  %1668 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 13
  %1669 = load float, float addrspace(3)* %1668, align 4, !tbaa !5
  %1670 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 15), align 4, !tbaa !5
  %1671 = fmul contract float %1669, %1670
  %1672 = fsub contract float %1667, %1671
  store float %1672, float addrspace(3)* %1603, align 4, !tbaa !5
  %1673 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 14
  %1674 = load float, float addrspace(3)* %1673, align 8, !tbaa !5
  %1675 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 15), align 4, !tbaa !5
  %1676 = fmul contract float %1674, %1675
  %1677 = fsub contract float %1672, %1676
  store float %1677, float addrspace(3)* %1603, align 4, !tbaa !5
  %1678 = load float, float addrspace(3)* getelementptr inbounds ([16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 15), align 4, !tbaa !5
  %1679 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %1030, i32 15
  %1680 = fdiv contract float %1677, %1678
  store float %1680, float addrspace(3)* %1679, align 4, !tbaa !5
  br label %1681

1681:                                             ; preds = %398, %1029
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %6, label %1682, label %1806

1682:                                             ; preds = %1681
  %1683 = add nsw i32 %2, 1
  %1684 = mul nsw i32 %1683, %1
  %1685 = add nsw i32 %1684, %2
  %1686 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %1687 = zext i32 %1686 to i64
  %1688 = shl nuw nsw i64 %1687, 4
  %1689 = add nuw nsw i64 %5, 16
  %1690 = add nuw nsw i64 %1689, %1688
  %1691 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1692 = bitcast float addrspace(3)* %1691 to i32 addrspace(3)*
  %1693 = load i32, i32 addrspace(3)* %1692, align 4, !tbaa !5
  %1694 = sext i32 %1685 to i64
  %1695 = add nsw i64 %1690, %1694
  %1696 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1695
  %1697 = bitcast float addrspace(1)* %1696 to i32 addrspace(1)*
  store i32 %1693, i32 addrspace(1)* %1697, align 4, !tbaa !5
  %1698 = add nsw i32 %1685, %1
  %1699 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1700 = bitcast float addrspace(3)* %1699 to i32 addrspace(3)*
  %1701 = load i32, i32 addrspace(3)* %1700, align 4, !tbaa !5
  %1702 = sext i32 %1698 to i64
  %1703 = add nsw i64 %1690, %1702
  %1704 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1703
  %1705 = bitcast float addrspace(1)* %1704 to i32 addrspace(1)*
  store i32 %1701, i32 addrspace(1)* %1705, align 4, !tbaa !5
  %1706 = add nsw i32 %1698, %1
  %1707 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1708 = bitcast float addrspace(3)* %1707 to i32 addrspace(3)*
  %1709 = load i32, i32 addrspace(3)* %1708, align 4, !tbaa !5
  %1710 = sext i32 %1706 to i64
  %1711 = add nsw i64 %1690, %1710
  %1712 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1711
  %1713 = bitcast float addrspace(1)* %1712 to i32 addrspace(1)*
  store i32 %1709, i32 addrspace(1)* %1713, align 4, !tbaa !5
  %1714 = add nsw i32 %1706, %1
  %1715 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1716 = bitcast float addrspace(3)* %1715 to i32 addrspace(3)*
  %1717 = load i32, i32 addrspace(3)* %1716, align 4, !tbaa !5
  %1718 = sext i32 %1714 to i64
  %1719 = add nsw i64 %1690, %1718
  %1720 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1719
  %1721 = bitcast float addrspace(1)* %1720 to i32 addrspace(1)*
  store i32 %1717, i32 addrspace(1)* %1721, align 4, !tbaa !5
  %1722 = add nsw i32 %1714, %1
  %1723 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1724 = bitcast float addrspace(3)* %1723 to i32 addrspace(3)*
  %1725 = load i32, i32 addrspace(3)* %1724, align 4, !tbaa !5
  %1726 = sext i32 %1722 to i64
  %1727 = add nsw i64 %1690, %1726
  %1728 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1727
  %1729 = bitcast float addrspace(1)* %1728 to i32 addrspace(1)*
  store i32 %1725, i32 addrspace(1)* %1729, align 4, !tbaa !5
  %1730 = add nsw i32 %1722, %1
  %1731 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1732 = bitcast float addrspace(3)* %1731 to i32 addrspace(3)*
  %1733 = load i32, i32 addrspace(3)* %1732, align 4, !tbaa !5
  %1734 = sext i32 %1730 to i64
  %1735 = add nsw i64 %1690, %1734
  %1736 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1735
  %1737 = bitcast float addrspace(1)* %1736 to i32 addrspace(1)*
  store i32 %1733, i32 addrspace(1)* %1737, align 4, !tbaa !5
  %1738 = add nsw i32 %1730, %1
  %1739 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1740 = bitcast float addrspace(3)* %1739 to i32 addrspace(3)*
  %1741 = load i32, i32 addrspace(3)* %1740, align 4, !tbaa !5
  %1742 = sext i32 %1738 to i64
  %1743 = add nsw i64 %1690, %1742
  %1744 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1743
  %1745 = bitcast float addrspace(1)* %1744 to i32 addrspace(1)*
  store i32 %1741, i32 addrspace(1)* %1745, align 4, !tbaa !5
  %1746 = add nsw i32 %1738, %1
  %1747 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1748 = bitcast float addrspace(3)* %1747 to i32 addrspace(3)*
  %1749 = load i32, i32 addrspace(3)* %1748, align 4, !tbaa !5
  %1750 = sext i32 %1746 to i64
  %1751 = add nsw i64 %1690, %1750
  %1752 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1751
  %1753 = bitcast float addrspace(1)* %1752 to i32 addrspace(1)*
  store i32 %1749, i32 addrspace(1)* %1753, align 4, !tbaa !5
  %1754 = add nsw i32 %1746, %1
  %1755 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1756 = bitcast float addrspace(3)* %1755 to i32 addrspace(3)*
  %1757 = load i32, i32 addrspace(3)* %1756, align 4, !tbaa !5
  %1758 = sext i32 %1754 to i64
  %1759 = add nsw i64 %1690, %1758
  %1760 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1759
  %1761 = bitcast float addrspace(1)* %1760 to i32 addrspace(1)*
  store i32 %1757, i32 addrspace(1)* %1761, align 4, !tbaa !5
  %1762 = add nsw i32 %1754, %1
  %1763 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1764 = bitcast float addrspace(3)* %1763 to i32 addrspace(3)*
  %1765 = load i32, i32 addrspace(3)* %1764, align 4, !tbaa !5
  %1766 = sext i32 %1762 to i64
  %1767 = add nsw i64 %1690, %1766
  %1768 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1767
  %1769 = bitcast float addrspace(1)* %1768 to i32 addrspace(1)*
  store i32 %1765, i32 addrspace(1)* %1769, align 4, !tbaa !5
  %1770 = add nsw i32 %1762, %1
  %1771 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1772 = bitcast float addrspace(3)* %1771 to i32 addrspace(3)*
  %1773 = load i32, i32 addrspace(3)* %1772, align 4, !tbaa !5
  %1774 = sext i32 %1770 to i64
  %1775 = add nsw i64 %1690, %1774
  %1776 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1775
  %1777 = bitcast float addrspace(1)* %1776 to i32 addrspace(1)*
  store i32 %1773, i32 addrspace(1)* %1777, align 4, !tbaa !5
  %1778 = add nsw i32 %1770, %1
  %1779 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1780 = bitcast float addrspace(3)* %1779 to i32 addrspace(3)*
  %1781 = load i32, i32 addrspace(3)* %1780, align 4, !tbaa !5
  %1782 = sext i32 %1778 to i64
  %1783 = add nsw i64 %1690, %1782
  %1784 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1783
  %1785 = bitcast float addrspace(1)* %1784 to i32 addrspace(1)*
  store i32 %1781, i32 addrspace(1)* %1785, align 4, !tbaa !5
  %1786 = add nsw i32 %1778, %1
  %1787 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1788 = bitcast float addrspace(3)* %1787 to i32 addrspace(3)*
  %1789 = load i32, i32 addrspace(3)* %1788, align 4, !tbaa !5
  %1790 = sext i32 %1786 to i64
  %1791 = add nsw i64 %1690, %1790
  %1792 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1791
  %1793 = bitcast float addrspace(1)* %1792 to i32 addrspace(1)*
  store i32 %1789, i32 addrspace(1)* %1793, align 4, !tbaa !5
  %1794 = add nsw i32 %1786, %1
  %1795 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1796 = bitcast float addrspace(3)* %1795 to i32 addrspace(3)*
  %1797 = load i32, i32 addrspace(3)* %1796, align 4, !tbaa !5
  %1798 = sext i32 %1794 to i64
  %1799 = add nsw i64 %1690, %1798
  %1800 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1799
  %1801 = bitcast float addrspace(1)* %1800 to i32 addrspace(1)*
  store i32 %1797, i32 addrspace(1)* %1801, align 4, !tbaa !5
  %1802 = add nsw i32 %1794, %1
  %1803 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1804 = sext i32 %1802 to i64
  %1805 = add nsw i64 %1690, %1804
  br label %1937

1806:                                             ; preds = %1681
  %1807 = add nsw i32 %4, -16
  %1808 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %1809 = shl i32 %1808, 4
  %1810 = add i32 %2, 16
  %1811 = add i32 %1810, %1809
  %1812 = mul i32 %1811, %1
  %1813 = add i32 %1812, %2
  %1814 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 0, i32 %1807
  %1815 = bitcast float addrspace(3)* %1814 to i32 addrspace(3)*
  %1816 = load i32, i32 addrspace(3)* %1815, align 4, !tbaa !5
  %1817 = add nsw i32 %1813, %1807
  %1818 = sext i32 %1817 to i64
  %1819 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1818
  %1820 = bitcast float addrspace(1)* %1819 to i32 addrspace(1)*
  store i32 %1816, i32 addrspace(1)* %1820, align 4, !tbaa !5
  %1821 = add nsw i32 %1813, %1
  %1822 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 1, i32 %1807
  %1823 = bitcast float addrspace(3)* %1822 to i32 addrspace(3)*
  %1824 = load i32, i32 addrspace(3)* %1823, align 4, !tbaa !5
  %1825 = add nsw i32 %1821, %1807
  %1826 = sext i32 %1825 to i64
  %1827 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1826
  %1828 = bitcast float addrspace(1)* %1827 to i32 addrspace(1)*
  store i32 %1824, i32 addrspace(1)* %1828, align 4, !tbaa !5
  %1829 = add nsw i32 %1821, %1
  %1830 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 2, i32 %1807
  %1831 = bitcast float addrspace(3)* %1830 to i32 addrspace(3)*
  %1832 = load i32, i32 addrspace(3)* %1831, align 4, !tbaa !5
  %1833 = add nsw i32 %1829, %1807
  %1834 = sext i32 %1833 to i64
  %1835 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1834
  %1836 = bitcast float addrspace(1)* %1835 to i32 addrspace(1)*
  store i32 %1832, i32 addrspace(1)* %1836, align 4, !tbaa !5
  %1837 = add nsw i32 %1829, %1
  %1838 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 3, i32 %1807
  %1839 = bitcast float addrspace(3)* %1838 to i32 addrspace(3)*
  %1840 = load i32, i32 addrspace(3)* %1839, align 4, !tbaa !5
  %1841 = add nsw i32 %1837, %1807
  %1842 = sext i32 %1841 to i64
  %1843 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1842
  %1844 = bitcast float addrspace(1)* %1843 to i32 addrspace(1)*
  store i32 %1840, i32 addrspace(1)* %1844, align 4, !tbaa !5
  %1845 = add nsw i32 %1837, %1
  %1846 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 4, i32 %1807
  %1847 = bitcast float addrspace(3)* %1846 to i32 addrspace(3)*
  %1848 = load i32, i32 addrspace(3)* %1847, align 4, !tbaa !5
  %1849 = add nsw i32 %1845, %1807
  %1850 = sext i32 %1849 to i64
  %1851 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1850
  %1852 = bitcast float addrspace(1)* %1851 to i32 addrspace(1)*
  store i32 %1848, i32 addrspace(1)* %1852, align 4, !tbaa !5
  %1853 = add nsw i32 %1845, %1
  %1854 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 5, i32 %1807
  %1855 = bitcast float addrspace(3)* %1854 to i32 addrspace(3)*
  %1856 = load i32, i32 addrspace(3)* %1855, align 4, !tbaa !5
  %1857 = add nsw i32 %1853, %1807
  %1858 = sext i32 %1857 to i64
  %1859 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1858
  %1860 = bitcast float addrspace(1)* %1859 to i32 addrspace(1)*
  store i32 %1856, i32 addrspace(1)* %1860, align 4, !tbaa !5
  %1861 = add nsw i32 %1853, %1
  %1862 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 6, i32 %1807
  %1863 = bitcast float addrspace(3)* %1862 to i32 addrspace(3)*
  %1864 = load i32, i32 addrspace(3)* %1863, align 4, !tbaa !5
  %1865 = add nsw i32 %1861, %1807
  %1866 = sext i32 %1865 to i64
  %1867 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1866
  %1868 = bitcast float addrspace(1)* %1867 to i32 addrspace(1)*
  store i32 %1864, i32 addrspace(1)* %1868, align 4, !tbaa !5
  %1869 = add nsw i32 %1861, %1
  %1870 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 7, i32 %1807
  %1871 = bitcast float addrspace(3)* %1870 to i32 addrspace(3)*
  %1872 = load i32, i32 addrspace(3)* %1871, align 4, !tbaa !5
  %1873 = add nsw i32 %1869, %1807
  %1874 = sext i32 %1873 to i64
  %1875 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1874
  %1876 = bitcast float addrspace(1)* %1875 to i32 addrspace(1)*
  store i32 %1872, i32 addrspace(1)* %1876, align 4, !tbaa !5
  %1877 = add nsw i32 %1869, %1
  %1878 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 8, i32 %1807
  %1879 = bitcast float addrspace(3)* %1878 to i32 addrspace(3)*
  %1880 = load i32, i32 addrspace(3)* %1879, align 4, !tbaa !5
  %1881 = add nsw i32 %1877, %1807
  %1882 = sext i32 %1881 to i64
  %1883 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1882
  %1884 = bitcast float addrspace(1)* %1883 to i32 addrspace(1)*
  store i32 %1880, i32 addrspace(1)* %1884, align 4, !tbaa !5
  %1885 = add nsw i32 %1877, %1
  %1886 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 9, i32 %1807
  %1887 = bitcast float addrspace(3)* %1886 to i32 addrspace(3)*
  %1888 = load i32, i32 addrspace(3)* %1887, align 4, !tbaa !5
  %1889 = add nsw i32 %1885, %1807
  %1890 = sext i32 %1889 to i64
  %1891 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1890
  %1892 = bitcast float addrspace(1)* %1891 to i32 addrspace(1)*
  store i32 %1888, i32 addrspace(1)* %1892, align 4, !tbaa !5
  %1893 = add nsw i32 %1885, %1
  %1894 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 10, i32 %1807
  %1895 = bitcast float addrspace(3)* %1894 to i32 addrspace(3)*
  %1896 = load i32, i32 addrspace(3)* %1895, align 4, !tbaa !5
  %1897 = add nsw i32 %1893, %1807
  %1898 = sext i32 %1897 to i64
  %1899 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1898
  %1900 = bitcast float addrspace(1)* %1899 to i32 addrspace(1)*
  store i32 %1896, i32 addrspace(1)* %1900, align 4, !tbaa !5
  %1901 = add nsw i32 %1893, %1
  %1902 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 11, i32 %1807
  %1903 = bitcast float addrspace(3)* %1902 to i32 addrspace(3)*
  %1904 = load i32, i32 addrspace(3)* %1903, align 4, !tbaa !5
  %1905 = add nsw i32 %1901, %1807
  %1906 = sext i32 %1905 to i64
  %1907 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1906
  %1908 = bitcast float addrspace(1)* %1907 to i32 addrspace(1)*
  store i32 %1904, i32 addrspace(1)* %1908, align 4, !tbaa !5
  %1909 = add nsw i32 %1901, %1
  %1910 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 12, i32 %1807
  %1911 = bitcast float addrspace(3)* %1910 to i32 addrspace(3)*
  %1912 = load i32, i32 addrspace(3)* %1911, align 4, !tbaa !5
  %1913 = add nsw i32 %1909, %1807
  %1914 = sext i32 %1913 to i64
  %1915 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1914
  %1916 = bitcast float addrspace(1)* %1915 to i32 addrspace(1)*
  store i32 %1912, i32 addrspace(1)* %1916, align 4, !tbaa !5
  %1917 = add nsw i32 %1909, %1
  %1918 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 13, i32 %1807
  %1919 = bitcast float addrspace(3)* %1918 to i32 addrspace(3)*
  %1920 = load i32, i32 addrspace(3)* %1919, align 4, !tbaa !5
  %1921 = add nsw i32 %1917, %1807
  %1922 = sext i32 %1921 to i64
  %1923 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1922
  %1924 = bitcast float addrspace(1)* %1923 to i32 addrspace(1)*
  store i32 %1920, i32 addrspace(1)* %1924, align 4, !tbaa !5
  %1925 = add nsw i32 %1917, %1
  %1926 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 14, i32 %1807
  %1927 = bitcast float addrspace(3)* %1926 to i32 addrspace(3)*
  %1928 = load i32, i32 addrspace(3)* %1927, align 4, !tbaa !5
  %1929 = add nsw i32 %1925, %1807
  %1930 = sext i32 %1929 to i64
  %1931 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1930
  %1932 = bitcast float addrspace(1)* %1931 to i32 addrspace(1)*
  store i32 %1928, i32 addrspace(1)* %1932, align 4, !tbaa !5
  %1933 = add nsw i32 %1925, %1
  %1934 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 15, i32 %1807
  %1935 = add nsw i32 %1933, %1807
  %1936 = sext i32 %1935 to i64
  br label %1937

1937:                                             ; preds = %1806, %1682
  %1938 = phi i64 [ %1936, %1806 ], [ %1805, %1682 ]
  %1939 = phi float addrspace(3)* [ %1934, %1806 ], [ %1803, %1682 ]
  %1940 = bitcast float addrspace(3)* %1939 to i32 addrspace(3)*
  %1941 = load i32, i32 addrspace(3)* %1940, align 4, !tbaa !5
  %1942 = getelementptr inbounds float, float addrspace(1)* %0, i64 %1938
  %1943 = bitcast float addrspace(1)* %1942 to i32 addrspace(1)*
  store i32 %1941, i32 addrspace(1)* %1943, align 4, !tbaa !5
  ret void
}

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z12lud_internalPfii(float addrspace(1)* nocapture %0, i32 %1, i32 %2) local_unnamed_addr #0 {
  %4 = sext i32 %2 to i64
  %5 = tail call i32 @llvm.amdgcn.workgroup.id.y() #3
  %6 = shl i32 %5, 4
  %7 = add i32 %2, 16
  %8 = add i32 %7, %6
  %9 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %10 = shl i32 %9, 4
  %11 = add i32 %7, %10
  %12 = tail call i32 @llvm.amdgcn.workitem.id.y() #3, !range !4
  %13 = zext i32 %12 to i64
  %14 = add nsw i64 %4, %13
  %15 = sext i32 %1 to i64
  %16 = mul i64 %14, %15
  %17 = sext i32 %11 to i64
  %18 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !4
  %19 = zext i32 %18 to i64
  %20 = add nsw i64 %17, %19
  %21 = add i64 %20, %16
  %22 = getelementptr inbounds float, float addrspace(1)* %0, i64 %21
  %23 = bitcast float addrspace(1)* %22 to i32 addrspace(1)*
  %24 = load i32, i32 addrspace(1)* %23, align 4, !tbaa !5
  %25 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 %12, i32 %18
  %26 = bitcast float addrspace(3)* %25 to i32 addrspace(3)*
  store i32 %24, i32 addrspace(3)* %26, align 4, !tbaa !5
  %27 = sext i32 %8 to i64
  %28 = add nsw i64 %27, %13
  %29 = mul i64 %28, %15
  %30 = add i64 %29, %19
  %31 = add i64 %30, %4
  %32 = getelementptr inbounds float, float addrspace(1)* %0, i64 %31
  %33 = bitcast float addrspace(1)* %32 to i32 addrspace(1)*
  %34 = load i32, i32 addrspace(1)* %33, align 4, !tbaa !5
  %35 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 %18
  %36 = bitcast float addrspace(3)* %35 to i32 addrspace(3)*
  store i32 %34, i32 addrspace(3)* %36, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %37 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 0
  %38 = load float, float addrspace(3)* %37, align 16, !tbaa !5
  %39 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 0, i32 %18
  %40 = load float, float addrspace(3)* %39, align 4, !tbaa !5
  %41 = fmul contract float %38, %40
  %42 = fadd contract float %41, 0.000000e+00
  %43 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 1
  %44 = load float, float addrspace(3)* %43, align 4, !tbaa !5
  %45 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 1, i32 %18
  %46 = load float, float addrspace(3)* %45, align 4, !tbaa !5
  %47 = fmul contract float %44, %46
  %48 = fadd contract float %42, %47
  %49 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 2
  %50 = load float, float addrspace(3)* %49, align 8, !tbaa !5
  %51 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 2, i32 %18
  %52 = load float, float addrspace(3)* %51, align 4, !tbaa !5
  %53 = fmul contract float %50, %52
  %54 = fadd contract float %48, %53
  %55 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 3
  %56 = load float, float addrspace(3)* %55, align 4, !tbaa !5
  %57 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 3, i32 %18
  %58 = load float, float addrspace(3)* %57, align 4, !tbaa !5
  %59 = fmul contract float %56, %58
  %60 = fadd contract float %54, %59
  %61 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 4
  %62 = load float, float addrspace(3)* %61, align 16, !tbaa !5
  %63 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 4, i32 %18
  %64 = load float, float addrspace(3)* %63, align 4, !tbaa !5
  %65 = fmul contract float %62, %64
  %66 = fadd contract float %60, %65
  %67 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 5
  %68 = load float, float addrspace(3)* %67, align 4, !tbaa !5
  %69 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 5, i32 %18
  %70 = load float, float addrspace(3)* %69, align 4, !tbaa !5
  %71 = fmul contract float %68, %70
  %72 = fadd contract float %66, %71
  %73 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 6
  %74 = load float, float addrspace(3)* %73, align 8, !tbaa !5
  %75 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 6, i32 %18
  %76 = load float, float addrspace(3)* %75, align 4, !tbaa !5
  %77 = fmul contract float %74, %76
  %78 = fadd contract float %72, %77
  %79 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 7
  %80 = load float, float addrspace(3)* %79, align 4, !tbaa !5
  %81 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 7, i32 %18
  %82 = load float, float addrspace(3)* %81, align 4, !tbaa !5
  %83 = fmul contract float %80, %82
  %84 = fadd contract float %78, %83
  %85 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 8
  %86 = load float, float addrspace(3)* %85, align 16, !tbaa !5
  %87 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 8, i32 %18
  %88 = load float, float addrspace(3)* %87, align 4, !tbaa !5
  %89 = fmul contract float %86, %88
  %90 = fadd contract float %84, %89
  %91 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 9
  %92 = load float, float addrspace(3)* %91, align 4, !tbaa !5
  %93 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 9, i32 %18
  %94 = load float, float addrspace(3)* %93, align 4, !tbaa !5
  %95 = fmul contract float %92, %94
  %96 = fadd contract float %90, %95
  %97 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 10
  %98 = load float, float addrspace(3)* %97, align 8, !tbaa !5
  %99 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 10, i32 %18
  %100 = load float, float addrspace(3)* %99, align 4, !tbaa !5
  %101 = fmul contract float %98, %100
  %102 = fadd contract float %96, %101
  %103 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 11
  %104 = load float, float addrspace(3)* %103, align 4, !tbaa !5
  %105 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 11, i32 %18
  %106 = load float, float addrspace(3)* %105, align 4, !tbaa !5
  %107 = fmul contract float %104, %106
  %108 = fadd contract float %102, %107
  %109 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 12
  %110 = load float, float addrspace(3)* %109, align 16, !tbaa !5
  %111 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 12, i32 %18
  %112 = load float, float addrspace(3)* %111, align 4, !tbaa !5
  %113 = fmul contract float %110, %112
  %114 = fadd contract float %108, %113
  %115 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 13
  %116 = load float, float addrspace(3)* %115, align 4, !tbaa !5
  %117 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 13, i32 %18
  %118 = load float, float addrspace(3)* %117, align 4, !tbaa !5
  %119 = fmul contract float %116, %118
  %120 = fadd contract float %114, %119
  %121 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 14
  %122 = load float, float addrspace(3)* %121, align 8, !tbaa !5
  %123 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 14, i32 %18
  %124 = load float, float addrspace(3)* %123, align 4, !tbaa !5
  %125 = fmul contract float %122, %124
  %126 = fadd contract float %120, %125
  %127 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 15
  %128 = load float, float addrspace(3)* %127, align 4, !tbaa !5
  %129 = getelementptr inbounds [16 x [16 x float]], [16 x [16 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 15, i32 %18
  %130 = load float, float addrspace(3)* %129, align 4, !tbaa !5
  %131 = fmul contract float %128, %130
  %132 = fadd contract float %126, %131
  %133 = add i64 %20, %29
  %134 = getelementptr inbounds float, float addrspace(1)* %0, i64 %133
  %135 = load float, float addrspace(1)* %134, align 4, !tbaa !5
  %136 = fsub contract float %135, %132
  store float %136, float addrspace(1)* %134, align 4, !tbaa !5
  ret void
}

; Function Attrs: convergent nounwind willreturn
declare void @llvm.amdgcn.s.barrier() #1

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
