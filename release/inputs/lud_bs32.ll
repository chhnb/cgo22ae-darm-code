; ModuleID = '/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/LUD/lud_kernel.hip.cpp'
source_filename = "/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/LUD/lud_kernel.hip.cpp"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

@_ZZ12lud_diagonalPfiiE6shadow = internal unnamed_addr addrspace(3) global [32 x [32 x float]] undef, align 16
@_ZZ13lud_perimeterPfiiE3dia = internal unnamed_addr addrspace(3) global [32 x [32 x float]] undef, align 16
@_ZZ13lud_perimeterPfiiE8peri_row = internal unnamed_addr addrspace(3) global [32 x [32 x float]] undef, align 16
@_ZZ13lud_perimeterPfiiE8peri_col = internal unnamed_addr addrspace(3) global [32 x [32 x float]] undef, align 16
@_ZZ12lud_internalPfiiE8peri_row = internal unnamed_addr addrspace(3) global [32 x [32 x float]] undef, align 16
@_ZZ12lud_internalPfiiE8peri_col = internal unnamed_addr addrspace(3) global [32 x [32 x float]] undef, align 16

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
  %13 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 0, i32 %6
  %14 = bitcast float addrspace(3)* %13 to i32 addrspace(3)*
  store i32 %12, i32 addrspace(3)* %14, align 4, !tbaa !5
  %15 = add nsw i32 %5, %1
  %16 = sext i32 %15 to i64
  %17 = add nsw i64 %16, %7
  %18 = getelementptr inbounds float, float addrspace(1)* %0, i64 %17
  %19 = bitcast float addrspace(1)* %18 to i32 addrspace(1)*
  %20 = load i32, i32 addrspace(1)* %19, align 4, !tbaa !5
  %21 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 1, i32 %6
  %22 = bitcast float addrspace(3)* %21 to i32 addrspace(3)*
  store i32 %20, i32 addrspace(3)* %22, align 4, !tbaa !5
  %23 = add nsw i32 %15, %1
  %24 = sext i32 %23 to i64
  %25 = add nsw i64 %24, %7
  %26 = getelementptr inbounds float, float addrspace(1)* %0, i64 %25
  %27 = bitcast float addrspace(1)* %26 to i32 addrspace(1)*
  %28 = load i32, i32 addrspace(1)* %27, align 4, !tbaa !5
  %29 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 2, i32 %6
  %30 = bitcast float addrspace(3)* %29 to i32 addrspace(3)*
  store i32 %28, i32 addrspace(3)* %30, align 4, !tbaa !5
  %31 = add nsw i32 %23, %1
  %32 = sext i32 %31 to i64
  %33 = add nsw i64 %32, %7
  %34 = getelementptr inbounds float, float addrspace(1)* %0, i64 %33
  %35 = bitcast float addrspace(1)* %34 to i32 addrspace(1)*
  %36 = load i32, i32 addrspace(1)* %35, align 4, !tbaa !5
  %37 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 3, i32 %6
  %38 = bitcast float addrspace(3)* %37 to i32 addrspace(3)*
  store i32 %36, i32 addrspace(3)* %38, align 4, !tbaa !5
  %39 = add nsw i32 %31, %1
  %40 = sext i32 %39 to i64
  %41 = add nsw i64 %40, %7
  %42 = getelementptr inbounds float, float addrspace(1)* %0, i64 %41
  %43 = bitcast float addrspace(1)* %42 to i32 addrspace(1)*
  %44 = load i32, i32 addrspace(1)* %43, align 4, !tbaa !5
  %45 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 4, i32 %6
  %46 = bitcast float addrspace(3)* %45 to i32 addrspace(3)*
  store i32 %44, i32 addrspace(3)* %46, align 4, !tbaa !5
  %47 = add nsw i32 %39, %1
  %48 = sext i32 %47 to i64
  %49 = add nsw i64 %48, %7
  %50 = getelementptr inbounds float, float addrspace(1)* %0, i64 %49
  %51 = bitcast float addrspace(1)* %50 to i32 addrspace(1)*
  %52 = load i32, i32 addrspace(1)* %51, align 4, !tbaa !5
  %53 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 5, i32 %6
  %54 = bitcast float addrspace(3)* %53 to i32 addrspace(3)*
  store i32 %52, i32 addrspace(3)* %54, align 4, !tbaa !5
  %55 = add nsw i32 %47, %1
  %56 = sext i32 %55 to i64
  %57 = add nsw i64 %56, %7
  %58 = getelementptr inbounds float, float addrspace(1)* %0, i64 %57
  %59 = bitcast float addrspace(1)* %58 to i32 addrspace(1)*
  %60 = load i32, i32 addrspace(1)* %59, align 4, !tbaa !5
  %61 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 6, i32 %6
  %62 = bitcast float addrspace(3)* %61 to i32 addrspace(3)*
  store i32 %60, i32 addrspace(3)* %62, align 4, !tbaa !5
  %63 = add nsw i32 %55, %1
  %64 = sext i32 %63 to i64
  %65 = add nsw i64 %64, %7
  %66 = getelementptr inbounds float, float addrspace(1)* %0, i64 %65
  %67 = bitcast float addrspace(1)* %66 to i32 addrspace(1)*
  %68 = load i32, i32 addrspace(1)* %67, align 4, !tbaa !5
  %69 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 7, i32 %6
  %70 = bitcast float addrspace(3)* %69 to i32 addrspace(3)*
  store i32 %68, i32 addrspace(3)* %70, align 4, !tbaa !5
  %71 = add nsw i32 %63, %1
  %72 = sext i32 %71 to i64
  %73 = add nsw i64 %72, %7
  %74 = getelementptr inbounds float, float addrspace(1)* %0, i64 %73
  %75 = bitcast float addrspace(1)* %74 to i32 addrspace(1)*
  %76 = load i32, i32 addrspace(1)* %75, align 4, !tbaa !5
  %77 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 8, i32 %6
  %78 = bitcast float addrspace(3)* %77 to i32 addrspace(3)*
  store i32 %76, i32 addrspace(3)* %78, align 4, !tbaa !5
  %79 = add nsw i32 %71, %1
  %80 = sext i32 %79 to i64
  %81 = add nsw i64 %80, %7
  %82 = getelementptr inbounds float, float addrspace(1)* %0, i64 %81
  %83 = bitcast float addrspace(1)* %82 to i32 addrspace(1)*
  %84 = load i32, i32 addrspace(1)* %83, align 4, !tbaa !5
  %85 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 9, i32 %6
  %86 = bitcast float addrspace(3)* %85 to i32 addrspace(3)*
  store i32 %84, i32 addrspace(3)* %86, align 4, !tbaa !5
  %87 = add nsw i32 %79, %1
  %88 = sext i32 %87 to i64
  %89 = add nsw i64 %88, %7
  %90 = getelementptr inbounds float, float addrspace(1)* %0, i64 %89
  %91 = bitcast float addrspace(1)* %90 to i32 addrspace(1)*
  %92 = load i32, i32 addrspace(1)* %91, align 4, !tbaa !5
  %93 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 10, i32 %6
  %94 = bitcast float addrspace(3)* %93 to i32 addrspace(3)*
  store i32 %92, i32 addrspace(3)* %94, align 4, !tbaa !5
  %95 = add nsw i32 %87, %1
  %96 = sext i32 %95 to i64
  %97 = add nsw i64 %96, %7
  %98 = getelementptr inbounds float, float addrspace(1)* %0, i64 %97
  %99 = bitcast float addrspace(1)* %98 to i32 addrspace(1)*
  %100 = load i32, i32 addrspace(1)* %99, align 4, !tbaa !5
  %101 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 11, i32 %6
  %102 = bitcast float addrspace(3)* %101 to i32 addrspace(3)*
  store i32 %100, i32 addrspace(3)* %102, align 4, !tbaa !5
  %103 = add nsw i32 %95, %1
  %104 = sext i32 %103 to i64
  %105 = add nsw i64 %104, %7
  %106 = getelementptr inbounds float, float addrspace(1)* %0, i64 %105
  %107 = bitcast float addrspace(1)* %106 to i32 addrspace(1)*
  %108 = load i32, i32 addrspace(1)* %107, align 4, !tbaa !5
  %109 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 12, i32 %6
  %110 = bitcast float addrspace(3)* %109 to i32 addrspace(3)*
  store i32 %108, i32 addrspace(3)* %110, align 4, !tbaa !5
  %111 = add nsw i32 %103, %1
  %112 = sext i32 %111 to i64
  %113 = add nsw i64 %112, %7
  %114 = getelementptr inbounds float, float addrspace(1)* %0, i64 %113
  %115 = bitcast float addrspace(1)* %114 to i32 addrspace(1)*
  %116 = load i32, i32 addrspace(1)* %115, align 4, !tbaa !5
  %117 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 13, i32 %6
  %118 = bitcast float addrspace(3)* %117 to i32 addrspace(3)*
  store i32 %116, i32 addrspace(3)* %118, align 4, !tbaa !5
  %119 = add nsw i32 %111, %1
  %120 = sext i32 %119 to i64
  %121 = add nsw i64 %120, %7
  %122 = getelementptr inbounds float, float addrspace(1)* %0, i64 %121
  %123 = bitcast float addrspace(1)* %122 to i32 addrspace(1)*
  %124 = load i32, i32 addrspace(1)* %123, align 4, !tbaa !5
  %125 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 14, i32 %6
  %126 = bitcast float addrspace(3)* %125 to i32 addrspace(3)*
  store i32 %124, i32 addrspace(3)* %126, align 4, !tbaa !5
  %127 = add nsw i32 %119, %1
  %128 = sext i32 %127 to i64
  %129 = add nsw i64 %128, %7
  %130 = getelementptr inbounds float, float addrspace(1)* %0, i64 %129
  %131 = bitcast float addrspace(1)* %130 to i32 addrspace(1)*
  %132 = load i32, i32 addrspace(1)* %131, align 4, !tbaa !5
  %133 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 15, i32 %6
  %134 = bitcast float addrspace(3)* %133 to i32 addrspace(3)*
  store i32 %132, i32 addrspace(3)* %134, align 4, !tbaa !5
  %135 = add nsw i32 %127, %1
  %136 = sext i32 %135 to i64
  %137 = add nsw i64 %136, %7
  %138 = getelementptr inbounds float, float addrspace(1)* %0, i64 %137
  %139 = bitcast float addrspace(1)* %138 to i32 addrspace(1)*
  %140 = load i32, i32 addrspace(1)* %139, align 4, !tbaa !5
  %141 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 16, i32 %6
  %142 = bitcast float addrspace(3)* %141 to i32 addrspace(3)*
  store i32 %140, i32 addrspace(3)* %142, align 4, !tbaa !5
  %143 = add nsw i32 %135, %1
  %144 = sext i32 %143 to i64
  %145 = add nsw i64 %144, %7
  %146 = getelementptr inbounds float, float addrspace(1)* %0, i64 %145
  %147 = bitcast float addrspace(1)* %146 to i32 addrspace(1)*
  %148 = load i32, i32 addrspace(1)* %147, align 4, !tbaa !5
  %149 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 17, i32 %6
  %150 = bitcast float addrspace(3)* %149 to i32 addrspace(3)*
  store i32 %148, i32 addrspace(3)* %150, align 4, !tbaa !5
  %151 = add nsw i32 %143, %1
  %152 = sext i32 %151 to i64
  %153 = add nsw i64 %152, %7
  %154 = getelementptr inbounds float, float addrspace(1)* %0, i64 %153
  %155 = bitcast float addrspace(1)* %154 to i32 addrspace(1)*
  %156 = load i32, i32 addrspace(1)* %155, align 4, !tbaa !5
  %157 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 18, i32 %6
  %158 = bitcast float addrspace(3)* %157 to i32 addrspace(3)*
  store i32 %156, i32 addrspace(3)* %158, align 4, !tbaa !5
  %159 = add nsw i32 %151, %1
  %160 = sext i32 %159 to i64
  %161 = add nsw i64 %160, %7
  %162 = getelementptr inbounds float, float addrspace(1)* %0, i64 %161
  %163 = bitcast float addrspace(1)* %162 to i32 addrspace(1)*
  %164 = load i32, i32 addrspace(1)* %163, align 4, !tbaa !5
  %165 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 19, i32 %6
  %166 = bitcast float addrspace(3)* %165 to i32 addrspace(3)*
  store i32 %164, i32 addrspace(3)* %166, align 4, !tbaa !5
  %167 = add nsw i32 %159, %1
  %168 = sext i32 %167 to i64
  %169 = add nsw i64 %168, %7
  %170 = getelementptr inbounds float, float addrspace(1)* %0, i64 %169
  %171 = bitcast float addrspace(1)* %170 to i32 addrspace(1)*
  %172 = load i32, i32 addrspace(1)* %171, align 4, !tbaa !5
  %173 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 20, i32 %6
  %174 = bitcast float addrspace(3)* %173 to i32 addrspace(3)*
  store i32 %172, i32 addrspace(3)* %174, align 4, !tbaa !5
  %175 = add nsw i32 %167, %1
  %176 = sext i32 %175 to i64
  %177 = add nsw i64 %176, %7
  %178 = getelementptr inbounds float, float addrspace(1)* %0, i64 %177
  %179 = bitcast float addrspace(1)* %178 to i32 addrspace(1)*
  %180 = load i32, i32 addrspace(1)* %179, align 4, !tbaa !5
  %181 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 21, i32 %6
  %182 = bitcast float addrspace(3)* %181 to i32 addrspace(3)*
  store i32 %180, i32 addrspace(3)* %182, align 4, !tbaa !5
  %183 = add nsw i32 %175, %1
  %184 = sext i32 %183 to i64
  %185 = add nsw i64 %184, %7
  %186 = getelementptr inbounds float, float addrspace(1)* %0, i64 %185
  %187 = bitcast float addrspace(1)* %186 to i32 addrspace(1)*
  %188 = load i32, i32 addrspace(1)* %187, align 4, !tbaa !5
  %189 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 22, i32 %6
  %190 = bitcast float addrspace(3)* %189 to i32 addrspace(3)*
  store i32 %188, i32 addrspace(3)* %190, align 4, !tbaa !5
  %191 = add nsw i32 %183, %1
  %192 = sext i32 %191 to i64
  %193 = add nsw i64 %192, %7
  %194 = getelementptr inbounds float, float addrspace(1)* %0, i64 %193
  %195 = bitcast float addrspace(1)* %194 to i32 addrspace(1)*
  %196 = load i32, i32 addrspace(1)* %195, align 4, !tbaa !5
  %197 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 23, i32 %6
  %198 = bitcast float addrspace(3)* %197 to i32 addrspace(3)*
  store i32 %196, i32 addrspace(3)* %198, align 4, !tbaa !5
  %199 = add nsw i32 %191, %1
  %200 = sext i32 %199 to i64
  %201 = add nsw i64 %200, %7
  %202 = getelementptr inbounds float, float addrspace(1)* %0, i64 %201
  %203 = bitcast float addrspace(1)* %202 to i32 addrspace(1)*
  %204 = load i32, i32 addrspace(1)* %203, align 4, !tbaa !5
  %205 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 24, i32 %6
  %206 = bitcast float addrspace(3)* %205 to i32 addrspace(3)*
  store i32 %204, i32 addrspace(3)* %206, align 4, !tbaa !5
  %207 = add nsw i32 %199, %1
  %208 = sext i32 %207 to i64
  %209 = add nsw i64 %208, %7
  %210 = getelementptr inbounds float, float addrspace(1)* %0, i64 %209
  %211 = bitcast float addrspace(1)* %210 to i32 addrspace(1)*
  %212 = load i32, i32 addrspace(1)* %211, align 4, !tbaa !5
  %213 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 25, i32 %6
  %214 = bitcast float addrspace(3)* %213 to i32 addrspace(3)*
  store i32 %212, i32 addrspace(3)* %214, align 4, !tbaa !5
  %215 = add nsw i32 %207, %1
  %216 = sext i32 %215 to i64
  %217 = add nsw i64 %216, %7
  %218 = getelementptr inbounds float, float addrspace(1)* %0, i64 %217
  %219 = bitcast float addrspace(1)* %218 to i32 addrspace(1)*
  %220 = load i32, i32 addrspace(1)* %219, align 4, !tbaa !5
  %221 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 26, i32 %6
  %222 = bitcast float addrspace(3)* %221 to i32 addrspace(3)*
  store i32 %220, i32 addrspace(3)* %222, align 4, !tbaa !5
  %223 = add nsw i32 %215, %1
  %224 = sext i32 %223 to i64
  %225 = add nsw i64 %224, %7
  %226 = getelementptr inbounds float, float addrspace(1)* %0, i64 %225
  %227 = bitcast float addrspace(1)* %226 to i32 addrspace(1)*
  %228 = load i32, i32 addrspace(1)* %227, align 4, !tbaa !5
  %229 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 27, i32 %6
  %230 = bitcast float addrspace(3)* %229 to i32 addrspace(3)*
  store i32 %228, i32 addrspace(3)* %230, align 4, !tbaa !5
  %231 = add nsw i32 %223, %1
  %232 = sext i32 %231 to i64
  %233 = add nsw i64 %232, %7
  %234 = getelementptr inbounds float, float addrspace(1)* %0, i64 %233
  %235 = bitcast float addrspace(1)* %234 to i32 addrspace(1)*
  %236 = load i32, i32 addrspace(1)* %235, align 4, !tbaa !5
  %237 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 28, i32 %6
  %238 = bitcast float addrspace(3)* %237 to i32 addrspace(3)*
  store i32 %236, i32 addrspace(3)* %238, align 4, !tbaa !5
  %239 = add nsw i32 %231, %1
  %240 = sext i32 %239 to i64
  %241 = add nsw i64 %240, %7
  %242 = getelementptr inbounds float, float addrspace(1)* %0, i64 %241
  %243 = bitcast float addrspace(1)* %242 to i32 addrspace(1)*
  %244 = load i32, i32 addrspace(1)* %243, align 4, !tbaa !5
  %245 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 29, i32 %6
  %246 = bitcast float addrspace(3)* %245 to i32 addrspace(3)*
  store i32 %244, i32 addrspace(3)* %246, align 4, !tbaa !5
  %247 = add nsw i32 %239, %1
  %248 = sext i32 %247 to i64
  %249 = add nsw i64 %248, %7
  %250 = getelementptr inbounds float, float addrspace(1)* %0, i64 %249
  %251 = bitcast float addrspace(1)* %250 to i32 addrspace(1)*
  %252 = load i32, i32 addrspace(1)* %251, align 4, !tbaa !5
  %253 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 30, i32 %6
  %254 = bitcast float addrspace(3)* %253 to i32 addrspace(3)*
  store i32 %252, i32 addrspace(3)* %254, align 4, !tbaa !5
  %255 = add nsw i32 %247, %1
  %256 = sext i32 %255 to i64
  %257 = add nsw i64 %256, %7
  %258 = getelementptr inbounds float, float addrspace(1)* %0, i64 %257
  %259 = bitcast float addrspace(1)* %258 to i32 addrspace(1)*
  %260 = load i32, i32 addrspace(1)* %259, align 4, !tbaa !5
  %261 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 31, i32 %6
  %262 = bitcast float addrspace(3)* %261 to i32 addrspace(3)*
  store i32 %260, i32 addrspace(3)* %262, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %263 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 0
  br label %264

264:                                              ; preds = %3, %454
  %265 = phi i32 [ 0, %3 ], [ %367, %454 ]
  %266 = add nuw i32 %265, 1
  %267 = add nsw i32 %265, -1
  %268 = icmp ugt i32 %6, %265
  br i1 %268, label %269, label %366

269:                                              ; preds = %264
  %270 = icmp eq i32 %265, 0
  br i1 %270, label %271, label %273

271:                                              ; preds = %269
  %272 = load float, float addrspace(3)* %263, align 16, !tbaa !5
  br label %360

273:                                              ; preds = %269
  %274 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %265
  %275 = load float, float addrspace(3)* %274, align 4, !tbaa !5
  %276 = and i32 %265, 7
  %277 = icmp ult i32 %267, 7
  br i1 %277, label %342, label %278

278:                                              ; preds = %273
  %279 = and i32 %265, 2147483640
  br label %280

280:                                              ; preds = %280, %278
  %281 = phi float [ %275, %278 ], [ %338, %280 ]
  %282 = phi i32 [ 0, %278 ], [ %339, %280 ]
  %283 = phi i32 [ %279, %278 ], [ %340, %280 ]
  %284 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %282
  %285 = load float, float addrspace(3)* %284, align 16, !tbaa !5
  %286 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %282, i32 %265
  %287 = load float, float addrspace(3)* %286, align 4, !tbaa !5
  %288 = fmul contract float %285, %287
  %289 = fsub contract float %281, %288
  store float %289, float addrspace(3)* %274, align 4, !tbaa !5
  %290 = or i32 %282, 1
  %291 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %290
  %292 = load float, float addrspace(3)* %291, align 4, !tbaa !5
  %293 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %290, i32 %265
  %294 = load float, float addrspace(3)* %293, align 4, !tbaa !5
  %295 = fmul contract float %292, %294
  %296 = fsub contract float %289, %295
  store float %296, float addrspace(3)* %274, align 4, !tbaa !5
  %297 = or i32 %282, 2
  %298 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %297
  %299 = load float, float addrspace(3)* %298, align 8, !tbaa !5
  %300 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %297, i32 %265
  %301 = load float, float addrspace(3)* %300, align 4, !tbaa !5
  %302 = fmul contract float %299, %301
  %303 = fsub contract float %296, %302
  store float %303, float addrspace(3)* %274, align 4, !tbaa !5
  %304 = or i32 %282, 3
  %305 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %304
  %306 = load float, float addrspace(3)* %305, align 4, !tbaa !5
  %307 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %304, i32 %265
  %308 = load float, float addrspace(3)* %307, align 4, !tbaa !5
  %309 = fmul contract float %306, %308
  %310 = fsub contract float %303, %309
  store float %310, float addrspace(3)* %274, align 4, !tbaa !5
  %311 = or i32 %282, 4
  %312 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %311
  %313 = load float, float addrspace(3)* %312, align 16, !tbaa !5
  %314 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %311, i32 %265
  %315 = load float, float addrspace(3)* %314, align 4, !tbaa !5
  %316 = fmul contract float %313, %315
  %317 = fsub contract float %310, %316
  store float %317, float addrspace(3)* %274, align 4, !tbaa !5
  %318 = or i32 %282, 5
  %319 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %318
  %320 = load float, float addrspace(3)* %319, align 4, !tbaa !5
  %321 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %318, i32 %265
  %322 = load float, float addrspace(3)* %321, align 4, !tbaa !5
  %323 = fmul contract float %320, %322
  %324 = fsub contract float %317, %323
  store float %324, float addrspace(3)* %274, align 4, !tbaa !5
  %325 = or i32 %282, 6
  %326 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %325
  %327 = load float, float addrspace(3)* %326, align 8, !tbaa !5
  %328 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %325, i32 %265
  %329 = load float, float addrspace(3)* %328, align 4, !tbaa !5
  %330 = fmul contract float %327, %329
  %331 = fsub contract float %324, %330
  store float %331, float addrspace(3)* %274, align 4, !tbaa !5
  %332 = or i32 %282, 7
  %333 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %332
  %334 = load float, float addrspace(3)* %333, align 4, !tbaa !5
  %335 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %332, i32 %265
  %336 = load float, float addrspace(3)* %335, align 4, !tbaa !5
  %337 = fmul contract float %334, %336
  %338 = fsub contract float %331, %337
  store float %338, float addrspace(3)* %274, align 4, !tbaa !5
  %339 = add nuw nsw i32 %282, 8
  %340 = add i32 %283, -8
  %341 = icmp eq i32 %340, 0
  br i1 %341, label %342, label %280, !llvm.loop !9

342:                                              ; preds = %280, %273
  %343 = phi float [ undef, %273 ], [ %338, %280 ]
  %344 = phi float [ %275, %273 ], [ %338, %280 ]
  %345 = phi i32 [ 0, %273 ], [ %339, %280 ]
  %346 = icmp eq i32 %276, 0
  br i1 %346, label %360, label %347

347:                                              ; preds = %342, %347
  %348 = phi float [ %356, %347 ], [ %344, %342 ]
  %349 = phi i32 [ %357, %347 ], [ %345, %342 ]
  %350 = phi i32 [ %358, %347 ], [ %276, %342 ]
  %351 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %349
  %352 = load float, float addrspace(3)* %351, align 4, !tbaa !5
  %353 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %349, i32 %265
  %354 = load float, float addrspace(3)* %353, align 4, !tbaa !5
  %355 = fmul contract float %352, %354
  %356 = fsub contract float %348, %355
  store float %356, float addrspace(3)* %274, align 4, !tbaa !5
  %357 = add nuw nsw i32 %349, 1
  %358 = add i32 %350, -1
  %359 = icmp eq i32 %358, 0
  br i1 %359, label %360, label %347, !llvm.loop !11

360:                                              ; preds = %342, %347, %271
  %361 = phi float [ %272, %271 ], [ %343, %342 ], [ %356, %347 ]
  %362 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %265, i32 %265
  %363 = load float, float addrspace(3)* %362, align 4, !tbaa !5
  %364 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %6, i32 %265
  %365 = fdiv contract float %361, %363
  store float %365, float addrspace(3)* %364, align 4, !tbaa !5
  br label %366

366:                                              ; preds = %360, %264
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %367 = add nuw nsw i32 %265, 1
  br i1 %268, label %368, label %454

368:                                              ; preds = %366
  %369 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %6
  %370 = load float, float addrspace(3)* %369, align 4, !tbaa !5
  %371 = and i32 %266, 7
  %372 = icmp ult i32 %265, 7
  br i1 %372, label %437, label %373

373:                                              ; preds = %368
  %374 = and i32 %266, -8
  br label %375

375:                                              ; preds = %375, %373
  %376 = phi float [ %370, %373 ], [ %433, %375 ]
  %377 = phi i32 [ 0, %373 ], [ %434, %375 ]
  %378 = phi i32 [ %374, %373 ], [ %435, %375 ]
  %379 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %377
  %380 = load float, float addrspace(3)* %379, align 16, !tbaa !5
  %381 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %377, i32 %6
  %382 = load float, float addrspace(3)* %381, align 4, !tbaa !5
  %383 = fmul contract float %380, %382
  %384 = fsub contract float %376, %383
  store float %384, float addrspace(3)* %369, align 4, !tbaa !5
  %385 = or i32 %377, 1
  %386 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %385
  %387 = load float, float addrspace(3)* %386, align 4, !tbaa !5
  %388 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %385, i32 %6
  %389 = load float, float addrspace(3)* %388, align 4, !tbaa !5
  %390 = fmul contract float %387, %389
  %391 = fsub contract float %384, %390
  store float %391, float addrspace(3)* %369, align 4, !tbaa !5
  %392 = or i32 %377, 2
  %393 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %392
  %394 = load float, float addrspace(3)* %393, align 8, !tbaa !5
  %395 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %392, i32 %6
  %396 = load float, float addrspace(3)* %395, align 4, !tbaa !5
  %397 = fmul contract float %394, %396
  %398 = fsub contract float %391, %397
  store float %398, float addrspace(3)* %369, align 4, !tbaa !5
  %399 = or i32 %377, 3
  %400 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %399
  %401 = load float, float addrspace(3)* %400, align 4, !tbaa !5
  %402 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %399, i32 %6
  %403 = load float, float addrspace(3)* %402, align 4, !tbaa !5
  %404 = fmul contract float %401, %403
  %405 = fsub contract float %398, %404
  store float %405, float addrspace(3)* %369, align 4, !tbaa !5
  %406 = or i32 %377, 4
  %407 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %406
  %408 = load float, float addrspace(3)* %407, align 16, !tbaa !5
  %409 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %406, i32 %6
  %410 = load float, float addrspace(3)* %409, align 4, !tbaa !5
  %411 = fmul contract float %408, %410
  %412 = fsub contract float %405, %411
  store float %412, float addrspace(3)* %369, align 4, !tbaa !5
  %413 = or i32 %377, 5
  %414 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %413
  %415 = load float, float addrspace(3)* %414, align 4, !tbaa !5
  %416 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %413, i32 %6
  %417 = load float, float addrspace(3)* %416, align 4, !tbaa !5
  %418 = fmul contract float %415, %417
  %419 = fsub contract float %412, %418
  store float %419, float addrspace(3)* %369, align 4, !tbaa !5
  %420 = or i32 %377, 6
  %421 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %420
  %422 = load float, float addrspace(3)* %421, align 8, !tbaa !5
  %423 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %420, i32 %6
  %424 = load float, float addrspace(3)* %423, align 4, !tbaa !5
  %425 = fmul contract float %422, %424
  %426 = fsub contract float %419, %425
  store float %426, float addrspace(3)* %369, align 4, !tbaa !5
  %427 = or i32 %377, 7
  %428 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %427
  %429 = load float, float addrspace(3)* %428, align 4, !tbaa !5
  %430 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %427, i32 %6
  %431 = load float, float addrspace(3)* %430, align 4, !tbaa !5
  %432 = fmul contract float %429, %431
  %433 = fsub contract float %426, %432
  store float %433, float addrspace(3)* %369, align 4, !tbaa !5
  %434 = add nuw nsw i32 %377, 8
  %435 = add i32 %378, -8
  %436 = icmp eq i32 %435, 0
  br i1 %436, label %437, label %375, !llvm.loop !13

437:                                              ; preds = %375, %368
  %438 = phi float [ %370, %368 ], [ %433, %375 ]
  %439 = phi i32 [ 0, %368 ], [ %434, %375 ]
  %440 = icmp eq i32 %371, 0
  br i1 %440, label %454, label %441

441:                                              ; preds = %437, %441
  %442 = phi float [ %450, %441 ], [ %438, %437 ]
  %443 = phi i32 [ %451, %441 ], [ %439, %437 ]
  %444 = phi i32 [ %452, %441 ], [ %371, %437 ]
  %445 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %367, i32 %443
  %446 = load float, float addrspace(3)* %445, align 4, !tbaa !5
  %447 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_diagonalPfiiE6shadow, i32 0, i32 %443, i32 %6
  %448 = load float, float addrspace(3)* %447, align 4, !tbaa !5
  %449 = fmul contract float %446, %448
  %450 = fsub contract float %442, %449
  store float %450, float addrspace(3)* %369, align 4, !tbaa !5
  %451 = add nuw nsw i32 %443, 1
  %452 = add i32 %444, -1
  %453 = icmp eq i32 %452, 0
  br i1 %453, label %454, label %441, !llvm.loop !14

454:                                              ; preds = %437, %441, %366
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %455 = icmp eq i32 %367, 31
  br i1 %455, label %456, label %264, !llvm.loop !15

456:                                              ; preds = %454
  %457 = add nsw i32 %2, 1
  %458 = mul nsw i32 %457, %1
  %459 = add nsw i32 %458, %2
  %460 = load i32, i32 addrspace(3)* %22, align 4, !tbaa !5
  %461 = sext i32 %459 to i64
  %462 = add nsw i64 %461, %7
  %463 = getelementptr inbounds float, float addrspace(1)* %0, i64 %462
  %464 = bitcast float addrspace(1)* %463 to i32 addrspace(1)*
  store i32 %460, i32 addrspace(1)* %464, align 4, !tbaa !5
  %465 = add nsw i32 %459, %1
  %466 = load i32, i32 addrspace(3)* %30, align 4, !tbaa !5
  %467 = sext i32 %465 to i64
  %468 = add nsw i64 %467, %7
  %469 = getelementptr inbounds float, float addrspace(1)* %0, i64 %468
  %470 = bitcast float addrspace(1)* %469 to i32 addrspace(1)*
  store i32 %466, i32 addrspace(1)* %470, align 4, !tbaa !5
  %471 = add nsw i32 %465, %1
  %472 = load i32, i32 addrspace(3)* %38, align 4, !tbaa !5
  %473 = sext i32 %471 to i64
  %474 = add nsw i64 %473, %7
  %475 = getelementptr inbounds float, float addrspace(1)* %0, i64 %474
  %476 = bitcast float addrspace(1)* %475 to i32 addrspace(1)*
  store i32 %472, i32 addrspace(1)* %476, align 4, !tbaa !5
  %477 = add nsw i32 %471, %1
  %478 = load i32, i32 addrspace(3)* %46, align 4, !tbaa !5
  %479 = sext i32 %477 to i64
  %480 = add nsw i64 %479, %7
  %481 = getelementptr inbounds float, float addrspace(1)* %0, i64 %480
  %482 = bitcast float addrspace(1)* %481 to i32 addrspace(1)*
  store i32 %478, i32 addrspace(1)* %482, align 4, !tbaa !5
  %483 = add nsw i32 %477, %1
  %484 = load i32, i32 addrspace(3)* %54, align 4, !tbaa !5
  %485 = sext i32 %483 to i64
  %486 = add nsw i64 %485, %7
  %487 = getelementptr inbounds float, float addrspace(1)* %0, i64 %486
  %488 = bitcast float addrspace(1)* %487 to i32 addrspace(1)*
  store i32 %484, i32 addrspace(1)* %488, align 4, !tbaa !5
  %489 = add nsw i32 %483, %1
  %490 = load i32, i32 addrspace(3)* %62, align 4, !tbaa !5
  %491 = sext i32 %489 to i64
  %492 = add nsw i64 %491, %7
  %493 = getelementptr inbounds float, float addrspace(1)* %0, i64 %492
  %494 = bitcast float addrspace(1)* %493 to i32 addrspace(1)*
  store i32 %490, i32 addrspace(1)* %494, align 4, !tbaa !5
  %495 = add nsw i32 %489, %1
  %496 = load i32, i32 addrspace(3)* %70, align 4, !tbaa !5
  %497 = sext i32 %495 to i64
  %498 = add nsw i64 %497, %7
  %499 = getelementptr inbounds float, float addrspace(1)* %0, i64 %498
  %500 = bitcast float addrspace(1)* %499 to i32 addrspace(1)*
  store i32 %496, i32 addrspace(1)* %500, align 4, !tbaa !5
  %501 = add nsw i32 %495, %1
  %502 = load i32, i32 addrspace(3)* %78, align 4, !tbaa !5
  %503 = sext i32 %501 to i64
  %504 = add nsw i64 %503, %7
  %505 = getelementptr inbounds float, float addrspace(1)* %0, i64 %504
  %506 = bitcast float addrspace(1)* %505 to i32 addrspace(1)*
  store i32 %502, i32 addrspace(1)* %506, align 4, !tbaa !5
  %507 = add nsw i32 %501, %1
  %508 = load i32, i32 addrspace(3)* %86, align 4, !tbaa !5
  %509 = sext i32 %507 to i64
  %510 = add nsw i64 %509, %7
  %511 = getelementptr inbounds float, float addrspace(1)* %0, i64 %510
  %512 = bitcast float addrspace(1)* %511 to i32 addrspace(1)*
  store i32 %508, i32 addrspace(1)* %512, align 4, !tbaa !5
  %513 = add nsw i32 %507, %1
  %514 = load i32, i32 addrspace(3)* %94, align 4, !tbaa !5
  %515 = sext i32 %513 to i64
  %516 = add nsw i64 %515, %7
  %517 = getelementptr inbounds float, float addrspace(1)* %0, i64 %516
  %518 = bitcast float addrspace(1)* %517 to i32 addrspace(1)*
  store i32 %514, i32 addrspace(1)* %518, align 4, !tbaa !5
  %519 = add nsw i32 %513, %1
  %520 = load i32, i32 addrspace(3)* %102, align 4, !tbaa !5
  %521 = sext i32 %519 to i64
  %522 = add nsw i64 %521, %7
  %523 = getelementptr inbounds float, float addrspace(1)* %0, i64 %522
  %524 = bitcast float addrspace(1)* %523 to i32 addrspace(1)*
  store i32 %520, i32 addrspace(1)* %524, align 4, !tbaa !5
  %525 = add nsw i32 %519, %1
  %526 = load i32, i32 addrspace(3)* %110, align 4, !tbaa !5
  %527 = sext i32 %525 to i64
  %528 = add nsw i64 %527, %7
  %529 = getelementptr inbounds float, float addrspace(1)* %0, i64 %528
  %530 = bitcast float addrspace(1)* %529 to i32 addrspace(1)*
  store i32 %526, i32 addrspace(1)* %530, align 4, !tbaa !5
  %531 = add nsw i32 %525, %1
  %532 = load i32, i32 addrspace(3)* %118, align 4, !tbaa !5
  %533 = sext i32 %531 to i64
  %534 = add nsw i64 %533, %7
  %535 = getelementptr inbounds float, float addrspace(1)* %0, i64 %534
  %536 = bitcast float addrspace(1)* %535 to i32 addrspace(1)*
  store i32 %532, i32 addrspace(1)* %536, align 4, !tbaa !5
  %537 = add nsw i32 %531, %1
  %538 = load i32, i32 addrspace(3)* %126, align 4, !tbaa !5
  %539 = sext i32 %537 to i64
  %540 = add nsw i64 %539, %7
  %541 = getelementptr inbounds float, float addrspace(1)* %0, i64 %540
  %542 = bitcast float addrspace(1)* %541 to i32 addrspace(1)*
  store i32 %538, i32 addrspace(1)* %542, align 4, !tbaa !5
  %543 = add nsw i32 %537, %1
  %544 = load i32, i32 addrspace(3)* %134, align 4, !tbaa !5
  %545 = sext i32 %543 to i64
  %546 = add nsw i64 %545, %7
  %547 = getelementptr inbounds float, float addrspace(1)* %0, i64 %546
  %548 = bitcast float addrspace(1)* %547 to i32 addrspace(1)*
  store i32 %544, i32 addrspace(1)* %548, align 4, !tbaa !5
  %549 = add nsw i32 %543, %1
  %550 = load i32, i32 addrspace(3)* %142, align 4, !tbaa !5
  %551 = sext i32 %549 to i64
  %552 = add nsw i64 %551, %7
  %553 = getelementptr inbounds float, float addrspace(1)* %0, i64 %552
  %554 = bitcast float addrspace(1)* %553 to i32 addrspace(1)*
  store i32 %550, i32 addrspace(1)* %554, align 4, !tbaa !5
  %555 = add nsw i32 %549, %1
  %556 = load i32, i32 addrspace(3)* %150, align 4, !tbaa !5
  %557 = sext i32 %555 to i64
  %558 = add nsw i64 %557, %7
  %559 = getelementptr inbounds float, float addrspace(1)* %0, i64 %558
  %560 = bitcast float addrspace(1)* %559 to i32 addrspace(1)*
  store i32 %556, i32 addrspace(1)* %560, align 4, !tbaa !5
  %561 = add nsw i32 %555, %1
  %562 = load i32, i32 addrspace(3)* %158, align 4, !tbaa !5
  %563 = sext i32 %561 to i64
  %564 = add nsw i64 %563, %7
  %565 = getelementptr inbounds float, float addrspace(1)* %0, i64 %564
  %566 = bitcast float addrspace(1)* %565 to i32 addrspace(1)*
  store i32 %562, i32 addrspace(1)* %566, align 4, !tbaa !5
  %567 = add nsw i32 %561, %1
  %568 = load i32, i32 addrspace(3)* %166, align 4, !tbaa !5
  %569 = sext i32 %567 to i64
  %570 = add nsw i64 %569, %7
  %571 = getelementptr inbounds float, float addrspace(1)* %0, i64 %570
  %572 = bitcast float addrspace(1)* %571 to i32 addrspace(1)*
  store i32 %568, i32 addrspace(1)* %572, align 4, !tbaa !5
  %573 = add nsw i32 %567, %1
  %574 = load i32, i32 addrspace(3)* %174, align 4, !tbaa !5
  %575 = sext i32 %573 to i64
  %576 = add nsw i64 %575, %7
  %577 = getelementptr inbounds float, float addrspace(1)* %0, i64 %576
  %578 = bitcast float addrspace(1)* %577 to i32 addrspace(1)*
  store i32 %574, i32 addrspace(1)* %578, align 4, !tbaa !5
  %579 = add nsw i32 %573, %1
  %580 = load i32, i32 addrspace(3)* %182, align 4, !tbaa !5
  %581 = sext i32 %579 to i64
  %582 = add nsw i64 %581, %7
  %583 = getelementptr inbounds float, float addrspace(1)* %0, i64 %582
  %584 = bitcast float addrspace(1)* %583 to i32 addrspace(1)*
  store i32 %580, i32 addrspace(1)* %584, align 4, !tbaa !5
  %585 = add nsw i32 %579, %1
  %586 = load i32, i32 addrspace(3)* %190, align 4, !tbaa !5
  %587 = sext i32 %585 to i64
  %588 = add nsw i64 %587, %7
  %589 = getelementptr inbounds float, float addrspace(1)* %0, i64 %588
  %590 = bitcast float addrspace(1)* %589 to i32 addrspace(1)*
  store i32 %586, i32 addrspace(1)* %590, align 4, !tbaa !5
  %591 = add nsw i32 %585, %1
  %592 = load i32, i32 addrspace(3)* %198, align 4, !tbaa !5
  %593 = sext i32 %591 to i64
  %594 = add nsw i64 %593, %7
  %595 = getelementptr inbounds float, float addrspace(1)* %0, i64 %594
  %596 = bitcast float addrspace(1)* %595 to i32 addrspace(1)*
  store i32 %592, i32 addrspace(1)* %596, align 4, !tbaa !5
  %597 = add nsw i32 %591, %1
  %598 = load i32, i32 addrspace(3)* %206, align 4, !tbaa !5
  %599 = sext i32 %597 to i64
  %600 = add nsw i64 %599, %7
  %601 = getelementptr inbounds float, float addrspace(1)* %0, i64 %600
  %602 = bitcast float addrspace(1)* %601 to i32 addrspace(1)*
  store i32 %598, i32 addrspace(1)* %602, align 4, !tbaa !5
  %603 = add nsw i32 %597, %1
  %604 = load i32, i32 addrspace(3)* %214, align 4, !tbaa !5
  %605 = sext i32 %603 to i64
  %606 = add nsw i64 %605, %7
  %607 = getelementptr inbounds float, float addrspace(1)* %0, i64 %606
  %608 = bitcast float addrspace(1)* %607 to i32 addrspace(1)*
  store i32 %604, i32 addrspace(1)* %608, align 4, !tbaa !5
  %609 = add nsw i32 %603, %1
  %610 = load i32, i32 addrspace(3)* %222, align 4, !tbaa !5
  %611 = sext i32 %609 to i64
  %612 = add nsw i64 %611, %7
  %613 = getelementptr inbounds float, float addrspace(1)* %0, i64 %612
  %614 = bitcast float addrspace(1)* %613 to i32 addrspace(1)*
  store i32 %610, i32 addrspace(1)* %614, align 4, !tbaa !5
  %615 = add nsw i32 %609, %1
  %616 = load i32, i32 addrspace(3)* %230, align 4, !tbaa !5
  %617 = sext i32 %615 to i64
  %618 = add nsw i64 %617, %7
  %619 = getelementptr inbounds float, float addrspace(1)* %0, i64 %618
  %620 = bitcast float addrspace(1)* %619 to i32 addrspace(1)*
  store i32 %616, i32 addrspace(1)* %620, align 4, !tbaa !5
  %621 = add nsw i32 %615, %1
  %622 = load i32, i32 addrspace(3)* %238, align 4, !tbaa !5
  %623 = sext i32 %621 to i64
  %624 = add nsw i64 %623, %7
  %625 = getelementptr inbounds float, float addrspace(1)* %0, i64 %624
  %626 = bitcast float addrspace(1)* %625 to i32 addrspace(1)*
  store i32 %622, i32 addrspace(1)* %626, align 4, !tbaa !5
  %627 = add nsw i32 %621, %1
  %628 = load i32, i32 addrspace(3)* %246, align 4, !tbaa !5
  %629 = sext i32 %627 to i64
  %630 = add nsw i64 %629, %7
  %631 = getelementptr inbounds float, float addrspace(1)* %0, i64 %630
  %632 = bitcast float addrspace(1)* %631 to i32 addrspace(1)*
  store i32 %628, i32 addrspace(1)* %632, align 4, !tbaa !5
  %633 = add nsw i32 %627, %1
  %634 = load i32, i32 addrspace(3)* %254, align 4, !tbaa !5
  %635 = sext i32 %633 to i64
  %636 = add nsw i64 %635, %7
  %637 = getelementptr inbounds float, float addrspace(1)* %0, i64 %636
  %638 = bitcast float addrspace(1)* %637 to i32 addrspace(1)*
  store i32 %634, i32 addrspace(1)* %638, align 4, !tbaa !5
  %639 = add nsw i32 %633, %1
  %640 = load i32, i32 addrspace(3)* %262, align 4, !tbaa !5
  %641 = sext i32 %639 to i64
  %642 = add nsw i64 %641, %7
  %643 = getelementptr inbounds float, float addrspace(1)* %0, i64 %642
  %644 = bitcast float addrspace(1)* %643 to i32 addrspace(1)*
  store i32 %640, i32 addrspace(1)* %644, align 4, !tbaa !5
  ret void
}

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z13lud_perimeterPfii(float addrspace(1)* nocapture %0, i32 %1, i32 %2) local_unnamed_addr #0 {
  %4 = tail call i32 @llvm.amdgcn.workitem.id.x() #3, !range !4
  %5 = zext i32 %4 to i64
  %6 = icmp ult i32 %4, 32
  br i1 %6, label %7, label %378

7:                                                ; preds = %3
  %8 = mul nsw i32 %2, %1
  %9 = add nsw i32 %8, %2
  %10 = add nsw i32 %9, %4
  %11 = sext i32 %10 to i64
  %12 = getelementptr inbounds float, float addrspace(1)* %0, i64 %11
  %13 = bitcast float addrspace(1)* %12 to i32 addrspace(1)*
  %14 = load i32, i32 addrspace(1)* %13, align 4, !tbaa !5
  %15 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 %4
  %16 = bitcast float addrspace(3)* %15 to i32 addrspace(3)*
  store i32 %14, i32 addrspace(3)* %16, align 4, !tbaa !5
  %17 = add nsw i32 %9, %1
  %18 = add nsw i32 %17, %4
  %19 = sext i32 %18 to i64
  %20 = getelementptr inbounds float, float addrspace(1)* %0, i64 %19
  %21 = bitcast float addrspace(1)* %20 to i32 addrspace(1)*
  %22 = load i32, i32 addrspace(1)* %21, align 4, !tbaa !5
  %23 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 %4
  %24 = bitcast float addrspace(3)* %23 to i32 addrspace(3)*
  store i32 %22, i32 addrspace(3)* %24, align 4, !tbaa !5
  %25 = add nsw i32 %17, %1
  %26 = add nsw i32 %25, %4
  %27 = sext i32 %26 to i64
  %28 = getelementptr inbounds float, float addrspace(1)* %0, i64 %27
  %29 = bitcast float addrspace(1)* %28 to i32 addrspace(1)*
  %30 = load i32, i32 addrspace(1)* %29, align 4, !tbaa !5
  %31 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 %4
  %32 = bitcast float addrspace(3)* %31 to i32 addrspace(3)*
  store i32 %30, i32 addrspace(3)* %32, align 4, !tbaa !5
  %33 = add nsw i32 %25, %1
  %34 = add nsw i32 %33, %4
  %35 = sext i32 %34 to i64
  %36 = getelementptr inbounds float, float addrspace(1)* %0, i64 %35
  %37 = bitcast float addrspace(1)* %36 to i32 addrspace(1)*
  %38 = load i32, i32 addrspace(1)* %37, align 4, !tbaa !5
  %39 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 %4
  %40 = bitcast float addrspace(3)* %39 to i32 addrspace(3)*
  store i32 %38, i32 addrspace(3)* %40, align 4, !tbaa !5
  %41 = add nsw i32 %33, %1
  %42 = add nsw i32 %41, %4
  %43 = sext i32 %42 to i64
  %44 = getelementptr inbounds float, float addrspace(1)* %0, i64 %43
  %45 = bitcast float addrspace(1)* %44 to i32 addrspace(1)*
  %46 = load i32, i32 addrspace(1)* %45, align 4, !tbaa !5
  %47 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 %4
  %48 = bitcast float addrspace(3)* %47 to i32 addrspace(3)*
  store i32 %46, i32 addrspace(3)* %48, align 4, !tbaa !5
  %49 = add nsw i32 %41, %1
  %50 = add nsw i32 %49, %4
  %51 = sext i32 %50 to i64
  %52 = getelementptr inbounds float, float addrspace(1)* %0, i64 %51
  %53 = bitcast float addrspace(1)* %52 to i32 addrspace(1)*
  %54 = load i32, i32 addrspace(1)* %53, align 4, !tbaa !5
  %55 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 %4
  %56 = bitcast float addrspace(3)* %55 to i32 addrspace(3)*
  store i32 %54, i32 addrspace(3)* %56, align 4, !tbaa !5
  %57 = add nsw i32 %49, %1
  %58 = add nsw i32 %57, %4
  %59 = sext i32 %58 to i64
  %60 = getelementptr inbounds float, float addrspace(1)* %0, i64 %59
  %61 = bitcast float addrspace(1)* %60 to i32 addrspace(1)*
  %62 = load i32, i32 addrspace(1)* %61, align 4, !tbaa !5
  %63 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 %4
  %64 = bitcast float addrspace(3)* %63 to i32 addrspace(3)*
  store i32 %62, i32 addrspace(3)* %64, align 4, !tbaa !5
  %65 = add nsw i32 %57, %1
  %66 = add nsw i32 %65, %4
  %67 = sext i32 %66 to i64
  %68 = getelementptr inbounds float, float addrspace(1)* %0, i64 %67
  %69 = bitcast float addrspace(1)* %68 to i32 addrspace(1)*
  %70 = load i32, i32 addrspace(1)* %69, align 4, !tbaa !5
  %71 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 %4
  %72 = bitcast float addrspace(3)* %71 to i32 addrspace(3)*
  store i32 %70, i32 addrspace(3)* %72, align 4, !tbaa !5
  %73 = add nsw i32 %65, %1
  %74 = add nsw i32 %73, %4
  %75 = sext i32 %74 to i64
  %76 = getelementptr inbounds float, float addrspace(1)* %0, i64 %75
  %77 = bitcast float addrspace(1)* %76 to i32 addrspace(1)*
  %78 = load i32, i32 addrspace(1)* %77, align 4, !tbaa !5
  %79 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 %4
  %80 = bitcast float addrspace(3)* %79 to i32 addrspace(3)*
  store i32 %78, i32 addrspace(3)* %80, align 4, !tbaa !5
  %81 = add nsw i32 %73, %1
  %82 = add nsw i32 %81, %4
  %83 = sext i32 %82 to i64
  %84 = getelementptr inbounds float, float addrspace(1)* %0, i64 %83
  %85 = bitcast float addrspace(1)* %84 to i32 addrspace(1)*
  %86 = load i32, i32 addrspace(1)* %85, align 4, !tbaa !5
  %87 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 %4
  %88 = bitcast float addrspace(3)* %87 to i32 addrspace(3)*
  store i32 %86, i32 addrspace(3)* %88, align 4, !tbaa !5
  %89 = add nsw i32 %81, %1
  %90 = add nsw i32 %89, %4
  %91 = sext i32 %90 to i64
  %92 = getelementptr inbounds float, float addrspace(1)* %0, i64 %91
  %93 = bitcast float addrspace(1)* %92 to i32 addrspace(1)*
  %94 = load i32, i32 addrspace(1)* %93, align 4, !tbaa !5
  %95 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 %4
  %96 = bitcast float addrspace(3)* %95 to i32 addrspace(3)*
  store i32 %94, i32 addrspace(3)* %96, align 4, !tbaa !5
  %97 = add nsw i32 %89, %1
  %98 = add nsw i32 %97, %4
  %99 = sext i32 %98 to i64
  %100 = getelementptr inbounds float, float addrspace(1)* %0, i64 %99
  %101 = bitcast float addrspace(1)* %100 to i32 addrspace(1)*
  %102 = load i32, i32 addrspace(1)* %101, align 4, !tbaa !5
  %103 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 %4
  %104 = bitcast float addrspace(3)* %103 to i32 addrspace(3)*
  store i32 %102, i32 addrspace(3)* %104, align 4, !tbaa !5
  %105 = add nsw i32 %97, %1
  %106 = add nsw i32 %105, %4
  %107 = sext i32 %106 to i64
  %108 = getelementptr inbounds float, float addrspace(1)* %0, i64 %107
  %109 = bitcast float addrspace(1)* %108 to i32 addrspace(1)*
  %110 = load i32, i32 addrspace(1)* %109, align 4, !tbaa !5
  %111 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 %4
  %112 = bitcast float addrspace(3)* %111 to i32 addrspace(3)*
  store i32 %110, i32 addrspace(3)* %112, align 4, !tbaa !5
  %113 = add nsw i32 %105, %1
  %114 = add nsw i32 %113, %4
  %115 = sext i32 %114 to i64
  %116 = getelementptr inbounds float, float addrspace(1)* %0, i64 %115
  %117 = bitcast float addrspace(1)* %116 to i32 addrspace(1)*
  %118 = load i32, i32 addrspace(1)* %117, align 4, !tbaa !5
  %119 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 %4
  %120 = bitcast float addrspace(3)* %119 to i32 addrspace(3)*
  store i32 %118, i32 addrspace(3)* %120, align 4, !tbaa !5
  %121 = add nsw i32 %113, %1
  %122 = add nsw i32 %121, %4
  %123 = sext i32 %122 to i64
  %124 = getelementptr inbounds float, float addrspace(1)* %0, i64 %123
  %125 = bitcast float addrspace(1)* %124 to i32 addrspace(1)*
  %126 = load i32, i32 addrspace(1)* %125, align 4, !tbaa !5
  %127 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 %4
  %128 = bitcast float addrspace(3)* %127 to i32 addrspace(3)*
  store i32 %126, i32 addrspace(3)* %128, align 4, !tbaa !5
  %129 = add nsw i32 %121, %1
  %130 = add nsw i32 %129, %4
  %131 = sext i32 %130 to i64
  %132 = getelementptr inbounds float, float addrspace(1)* %0, i64 %131
  %133 = bitcast float addrspace(1)* %132 to i32 addrspace(1)*
  %134 = load i32, i32 addrspace(1)* %133, align 4, !tbaa !5
  %135 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 %4
  %136 = bitcast float addrspace(3)* %135 to i32 addrspace(3)*
  store i32 %134, i32 addrspace(3)* %136, align 4, !tbaa !5
  %137 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %138 = zext i32 %137 to i64
  %139 = shl nuw nsw i64 %138, 5
  %140 = add nuw nsw i64 %5, 32
  %141 = add nuw nsw i64 %140, %139
  %142 = sext i32 %9 to i64
  %143 = add nsw i64 %141, %142
  %144 = getelementptr inbounds float, float addrspace(1)* %0, i64 %143
  %145 = bitcast float addrspace(1)* %144 to i32 addrspace(1)*
  %146 = load i32, i32 addrspace(1)* %145, align 4, !tbaa !5
  %147 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %148 = bitcast float addrspace(3)* %147 to i32 addrspace(3)*
  store i32 %146, i32 addrspace(3)* %148, align 4, !tbaa !5
  %149 = sext i32 %17 to i64
  %150 = add nsw i64 %141, %149
  %151 = getelementptr inbounds float, float addrspace(1)* %0, i64 %150
  %152 = bitcast float addrspace(1)* %151 to i32 addrspace(1)*
  %153 = load i32, i32 addrspace(1)* %152, align 4, !tbaa !5
  %154 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %155 = bitcast float addrspace(3)* %154 to i32 addrspace(3)*
  store i32 %153, i32 addrspace(3)* %155, align 4, !tbaa !5
  %156 = sext i32 %25 to i64
  %157 = add nsw i64 %141, %156
  %158 = getelementptr inbounds float, float addrspace(1)* %0, i64 %157
  %159 = bitcast float addrspace(1)* %158 to i32 addrspace(1)*
  %160 = load i32, i32 addrspace(1)* %159, align 4, !tbaa !5
  %161 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %162 = bitcast float addrspace(3)* %161 to i32 addrspace(3)*
  store i32 %160, i32 addrspace(3)* %162, align 4, !tbaa !5
  %163 = sext i32 %33 to i64
  %164 = add nsw i64 %141, %163
  %165 = getelementptr inbounds float, float addrspace(1)* %0, i64 %164
  %166 = bitcast float addrspace(1)* %165 to i32 addrspace(1)*
  %167 = load i32, i32 addrspace(1)* %166, align 4, !tbaa !5
  %168 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %169 = bitcast float addrspace(3)* %168 to i32 addrspace(3)*
  store i32 %167, i32 addrspace(3)* %169, align 4, !tbaa !5
  %170 = sext i32 %41 to i64
  %171 = add nsw i64 %141, %170
  %172 = getelementptr inbounds float, float addrspace(1)* %0, i64 %171
  %173 = bitcast float addrspace(1)* %172 to i32 addrspace(1)*
  %174 = load i32, i32 addrspace(1)* %173, align 4, !tbaa !5
  %175 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %176 = bitcast float addrspace(3)* %175 to i32 addrspace(3)*
  store i32 %174, i32 addrspace(3)* %176, align 4, !tbaa !5
  %177 = sext i32 %49 to i64
  %178 = add nsw i64 %141, %177
  %179 = getelementptr inbounds float, float addrspace(1)* %0, i64 %178
  %180 = bitcast float addrspace(1)* %179 to i32 addrspace(1)*
  %181 = load i32, i32 addrspace(1)* %180, align 4, !tbaa !5
  %182 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %183 = bitcast float addrspace(3)* %182 to i32 addrspace(3)*
  store i32 %181, i32 addrspace(3)* %183, align 4, !tbaa !5
  %184 = sext i32 %57 to i64
  %185 = add nsw i64 %141, %184
  %186 = getelementptr inbounds float, float addrspace(1)* %0, i64 %185
  %187 = bitcast float addrspace(1)* %186 to i32 addrspace(1)*
  %188 = load i32, i32 addrspace(1)* %187, align 4, !tbaa !5
  %189 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %190 = bitcast float addrspace(3)* %189 to i32 addrspace(3)*
  store i32 %188, i32 addrspace(3)* %190, align 4, !tbaa !5
  %191 = sext i32 %65 to i64
  %192 = add nsw i64 %141, %191
  %193 = getelementptr inbounds float, float addrspace(1)* %0, i64 %192
  %194 = bitcast float addrspace(1)* %193 to i32 addrspace(1)*
  %195 = load i32, i32 addrspace(1)* %194, align 4, !tbaa !5
  %196 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %197 = bitcast float addrspace(3)* %196 to i32 addrspace(3)*
  store i32 %195, i32 addrspace(3)* %197, align 4, !tbaa !5
  %198 = sext i32 %73 to i64
  %199 = add nsw i64 %141, %198
  %200 = getelementptr inbounds float, float addrspace(1)* %0, i64 %199
  %201 = bitcast float addrspace(1)* %200 to i32 addrspace(1)*
  %202 = load i32, i32 addrspace(1)* %201, align 4, !tbaa !5
  %203 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %204 = bitcast float addrspace(3)* %203 to i32 addrspace(3)*
  store i32 %202, i32 addrspace(3)* %204, align 4, !tbaa !5
  %205 = sext i32 %81 to i64
  %206 = add nsw i64 %141, %205
  %207 = getelementptr inbounds float, float addrspace(1)* %0, i64 %206
  %208 = bitcast float addrspace(1)* %207 to i32 addrspace(1)*
  %209 = load i32, i32 addrspace(1)* %208, align 4, !tbaa !5
  %210 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %211 = bitcast float addrspace(3)* %210 to i32 addrspace(3)*
  store i32 %209, i32 addrspace(3)* %211, align 4, !tbaa !5
  %212 = sext i32 %89 to i64
  %213 = add nsw i64 %141, %212
  %214 = getelementptr inbounds float, float addrspace(1)* %0, i64 %213
  %215 = bitcast float addrspace(1)* %214 to i32 addrspace(1)*
  %216 = load i32, i32 addrspace(1)* %215, align 4, !tbaa !5
  %217 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %218 = bitcast float addrspace(3)* %217 to i32 addrspace(3)*
  store i32 %216, i32 addrspace(3)* %218, align 4, !tbaa !5
  %219 = sext i32 %97 to i64
  %220 = add nsw i64 %141, %219
  %221 = getelementptr inbounds float, float addrspace(1)* %0, i64 %220
  %222 = bitcast float addrspace(1)* %221 to i32 addrspace(1)*
  %223 = load i32, i32 addrspace(1)* %222, align 4, !tbaa !5
  %224 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %225 = bitcast float addrspace(3)* %224 to i32 addrspace(3)*
  store i32 %223, i32 addrspace(3)* %225, align 4, !tbaa !5
  %226 = sext i32 %105 to i64
  %227 = add nsw i64 %141, %226
  %228 = getelementptr inbounds float, float addrspace(1)* %0, i64 %227
  %229 = bitcast float addrspace(1)* %228 to i32 addrspace(1)*
  %230 = load i32, i32 addrspace(1)* %229, align 4, !tbaa !5
  %231 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %232 = bitcast float addrspace(3)* %231 to i32 addrspace(3)*
  store i32 %230, i32 addrspace(3)* %232, align 4, !tbaa !5
  %233 = sext i32 %113 to i64
  %234 = add nsw i64 %141, %233
  %235 = getelementptr inbounds float, float addrspace(1)* %0, i64 %234
  %236 = bitcast float addrspace(1)* %235 to i32 addrspace(1)*
  %237 = load i32, i32 addrspace(1)* %236, align 4, !tbaa !5
  %238 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %239 = bitcast float addrspace(3)* %238 to i32 addrspace(3)*
  store i32 %237, i32 addrspace(3)* %239, align 4, !tbaa !5
  %240 = sext i32 %121 to i64
  %241 = add nsw i64 %141, %240
  %242 = getelementptr inbounds float, float addrspace(1)* %0, i64 %241
  %243 = bitcast float addrspace(1)* %242 to i32 addrspace(1)*
  %244 = load i32, i32 addrspace(1)* %243, align 4, !tbaa !5
  %245 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %246 = bitcast float addrspace(3)* %245 to i32 addrspace(3)*
  store i32 %244, i32 addrspace(3)* %246, align 4, !tbaa !5
  %247 = sext i32 %129 to i64
  %248 = add nsw i64 %141, %247
  %249 = getelementptr inbounds float, float addrspace(1)* %0, i64 %248
  %250 = bitcast float addrspace(1)* %249 to i32 addrspace(1)*
  %251 = load i32, i32 addrspace(1)* %250, align 4, !tbaa !5
  %252 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %253 = bitcast float addrspace(3)* %252 to i32 addrspace(3)*
  store i32 %251, i32 addrspace(3)* %253, align 4, !tbaa !5
  %254 = add nsw i32 %129, %1
  %255 = sext i32 %254 to i64
  %256 = add nsw i64 %141, %255
  %257 = getelementptr inbounds float, float addrspace(1)* %0, i64 %256
  %258 = bitcast float addrspace(1)* %257 to i32 addrspace(1)*
  %259 = load i32, i32 addrspace(1)* %258, align 4, !tbaa !5
  %260 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %261 = bitcast float addrspace(3)* %260 to i32 addrspace(3)*
  store i32 %259, i32 addrspace(3)* %261, align 4, !tbaa !5
  %262 = add nsw i32 %254, %1
  %263 = sext i32 %262 to i64
  %264 = add nsw i64 %141, %263
  %265 = getelementptr inbounds float, float addrspace(1)* %0, i64 %264
  %266 = bitcast float addrspace(1)* %265 to i32 addrspace(1)*
  %267 = load i32, i32 addrspace(1)* %266, align 4, !tbaa !5
  %268 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %269 = bitcast float addrspace(3)* %268 to i32 addrspace(3)*
  store i32 %267, i32 addrspace(3)* %269, align 4, !tbaa !5
  %270 = add nsw i32 %262, %1
  %271 = sext i32 %270 to i64
  %272 = add nsw i64 %141, %271
  %273 = getelementptr inbounds float, float addrspace(1)* %0, i64 %272
  %274 = bitcast float addrspace(1)* %273 to i32 addrspace(1)*
  %275 = load i32, i32 addrspace(1)* %274, align 4, !tbaa !5
  %276 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %277 = bitcast float addrspace(3)* %276 to i32 addrspace(3)*
  store i32 %275, i32 addrspace(3)* %277, align 4, !tbaa !5
  %278 = add nsw i32 %270, %1
  %279 = sext i32 %278 to i64
  %280 = add nsw i64 %141, %279
  %281 = getelementptr inbounds float, float addrspace(1)* %0, i64 %280
  %282 = bitcast float addrspace(1)* %281 to i32 addrspace(1)*
  %283 = load i32, i32 addrspace(1)* %282, align 4, !tbaa !5
  %284 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %285 = bitcast float addrspace(3)* %284 to i32 addrspace(3)*
  store i32 %283, i32 addrspace(3)* %285, align 4, !tbaa !5
  %286 = add nsw i32 %278, %1
  %287 = sext i32 %286 to i64
  %288 = add nsw i64 %141, %287
  %289 = getelementptr inbounds float, float addrspace(1)* %0, i64 %288
  %290 = bitcast float addrspace(1)* %289 to i32 addrspace(1)*
  %291 = load i32, i32 addrspace(1)* %290, align 4, !tbaa !5
  %292 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %293 = bitcast float addrspace(3)* %292 to i32 addrspace(3)*
  store i32 %291, i32 addrspace(3)* %293, align 4, !tbaa !5
  %294 = add nsw i32 %286, %1
  %295 = sext i32 %294 to i64
  %296 = add nsw i64 %141, %295
  %297 = getelementptr inbounds float, float addrspace(1)* %0, i64 %296
  %298 = bitcast float addrspace(1)* %297 to i32 addrspace(1)*
  %299 = load i32, i32 addrspace(1)* %298, align 4, !tbaa !5
  %300 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %301 = bitcast float addrspace(3)* %300 to i32 addrspace(3)*
  store i32 %299, i32 addrspace(3)* %301, align 4, !tbaa !5
  %302 = add nsw i32 %294, %1
  %303 = sext i32 %302 to i64
  %304 = add nsw i64 %141, %303
  %305 = getelementptr inbounds float, float addrspace(1)* %0, i64 %304
  %306 = bitcast float addrspace(1)* %305 to i32 addrspace(1)*
  %307 = load i32, i32 addrspace(1)* %306, align 4, !tbaa !5
  %308 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %309 = bitcast float addrspace(3)* %308 to i32 addrspace(3)*
  store i32 %307, i32 addrspace(3)* %309, align 4, !tbaa !5
  %310 = add nsw i32 %302, %1
  %311 = sext i32 %310 to i64
  %312 = add nsw i64 %141, %311
  %313 = getelementptr inbounds float, float addrspace(1)* %0, i64 %312
  %314 = bitcast float addrspace(1)* %313 to i32 addrspace(1)*
  %315 = load i32, i32 addrspace(1)* %314, align 4, !tbaa !5
  %316 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %317 = bitcast float addrspace(3)* %316 to i32 addrspace(3)*
  store i32 %315, i32 addrspace(3)* %317, align 4, !tbaa !5
  %318 = add nsw i32 %310, %1
  %319 = sext i32 %318 to i64
  %320 = add nsw i64 %141, %319
  %321 = getelementptr inbounds float, float addrspace(1)* %0, i64 %320
  %322 = bitcast float addrspace(1)* %321 to i32 addrspace(1)*
  %323 = load i32, i32 addrspace(1)* %322, align 4, !tbaa !5
  %324 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %325 = bitcast float addrspace(3)* %324 to i32 addrspace(3)*
  store i32 %323, i32 addrspace(3)* %325, align 4, !tbaa !5
  %326 = add nsw i32 %318, %1
  %327 = sext i32 %326 to i64
  %328 = add nsw i64 %141, %327
  %329 = getelementptr inbounds float, float addrspace(1)* %0, i64 %328
  %330 = bitcast float addrspace(1)* %329 to i32 addrspace(1)*
  %331 = load i32, i32 addrspace(1)* %330, align 4, !tbaa !5
  %332 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %333 = bitcast float addrspace(3)* %332 to i32 addrspace(3)*
  store i32 %331, i32 addrspace(3)* %333, align 4, !tbaa !5
  %334 = add nsw i32 %326, %1
  %335 = sext i32 %334 to i64
  %336 = add nsw i64 %141, %335
  %337 = getelementptr inbounds float, float addrspace(1)* %0, i64 %336
  %338 = bitcast float addrspace(1)* %337 to i32 addrspace(1)*
  %339 = load i32, i32 addrspace(1)* %338, align 4, !tbaa !5
  %340 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %341 = bitcast float addrspace(3)* %340 to i32 addrspace(3)*
  store i32 %339, i32 addrspace(3)* %341, align 4, !tbaa !5
  %342 = add nsw i32 %334, %1
  %343 = sext i32 %342 to i64
  %344 = add nsw i64 %141, %343
  %345 = getelementptr inbounds float, float addrspace(1)* %0, i64 %344
  %346 = bitcast float addrspace(1)* %345 to i32 addrspace(1)*
  %347 = load i32, i32 addrspace(1)* %346, align 4, !tbaa !5
  %348 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 27, i32 %4
  %349 = bitcast float addrspace(3)* %348 to i32 addrspace(3)*
  store i32 %347, i32 addrspace(3)* %349, align 4, !tbaa !5
  %350 = add nsw i32 %342, %1
  %351 = sext i32 %350 to i64
  %352 = add nsw i64 %141, %351
  %353 = getelementptr inbounds float, float addrspace(1)* %0, i64 %352
  %354 = bitcast float addrspace(1)* %353 to i32 addrspace(1)*
  %355 = load i32, i32 addrspace(1)* %354, align 4, !tbaa !5
  %356 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 28, i32 %4
  %357 = bitcast float addrspace(3)* %356 to i32 addrspace(3)*
  store i32 %355, i32 addrspace(3)* %357, align 4, !tbaa !5
  %358 = add nsw i32 %350, %1
  %359 = sext i32 %358 to i64
  %360 = add nsw i64 %141, %359
  %361 = getelementptr inbounds float, float addrspace(1)* %0, i64 %360
  %362 = bitcast float addrspace(1)* %361 to i32 addrspace(1)*
  %363 = load i32, i32 addrspace(1)* %362, align 4, !tbaa !5
  %364 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 29, i32 %4
  %365 = bitcast float addrspace(3)* %364 to i32 addrspace(3)*
  store i32 %363, i32 addrspace(3)* %365, align 4, !tbaa !5
  %366 = add nsw i32 %358, %1
  %367 = sext i32 %366 to i64
  %368 = add nsw i64 %141, %367
  %369 = getelementptr inbounds float, float addrspace(1)* %0, i64 %368
  %370 = bitcast float addrspace(1)* %369 to i32 addrspace(1)*
  %371 = load i32, i32 addrspace(1)* %370, align 4, !tbaa !5
  %372 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 30, i32 %4
  %373 = bitcast float addrspace(3)* %372 to i32 addrspace(3)*
  store i32 %371, i32 addrspace(3)* %373, align 4, !tbaa !5
  %374 = add nsw i32 %366, %1
  %375 = sext i32 %374 to i64
  %376 = add nsw i64 %141, %375
  %377 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 31, i32 %4
  br label %767

378:                                              ; preds = %3
  %379 = add nsw i32 %4, -32
  %380 = add nsw i32 %2, 16
  %381 = mul nsw i32 %380, %1
  %382 = add nsw i32 %381, %2
  %383 = add nsw i32 %382, %379
  %384 = sext i32 %383 to i64
  %385 = getelementptr inbounds float, float addrspace(1)* %0, i64 %384
  %386 = bitcast float addrspace(1)* %385 to i32 addrspace(1)*
  %387 = load i32, i32 addrspace(1)* %386, align 4, !tbaa !5
  %388 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 %379
  %389 = bitcast float addrspace(3)* %388 to i32 addrspace(3)*
  store i32 %387, i32 addrspace(3)* %389, align 4, !tbaa !5
  %390 = add nsw i32 %382, %1
  %391 = add nsw i32 %390, %379
  %392 = sext i32 %391 to i64
  %393 = getelementptr inbounds float, float addrspace(1)* %0, i64 %392
  %394 = bitcast float addrspace(1)* %393 to i32 addrspace(1)*
  %395 = load i32, i32 addrspace(1)* %394, align 4, !tbaa !5
  %396 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 %379
  %397 = bitcast float addrspace(3)* %396 to i32 addrspace(3)*
  store i32 %395, i32 addrspace(3)* %397, align 4, !tbaa !5
  %398 = add nsw i32 %390, %1
  %399 = add nsw i32 %398, %379
  %400 = sext i32 %399 to i64
  %401 = getelementptr inbounds float, float addrspace(1)* %0, i64 %400
  %402 = bitcast float addrspace(1)* %401 to i32 addrspace(1)*
  %403 = load i32, i32 addrspace(1)* %402, align 4, !tbaa !5
  %404 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 %379
  %405 = bitcast float addrspace(3)* %404 to i32 addrspace(3)*
  store i32 %403, i32 addrspace(3)* %405, align 4, !tbaa !5
  %406 = add nsw i32 %398, %1
  %407 = add nsw i32 %406, %379
  %408 = sext i32 %407 to i64
  %409 = getelementptr inbounds float, float addrspace(1)* %0, i64 %408
  %410 = bitcast float addrspace(1)* %409 to i32 addrspace(1)*
  %411 = load i32, i32 addrspace(1)* %410, align 4, !tbaa !5
  %412 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 %379
  %413 = bitcast float addrspace(3)* %412 to i32 addrspace(3)*
  store i32 %411, i32 addrspace(3)* %413, align 4, !tbaa !5
  %414 = add nsw i32 %406, %1
  %415 = add nsw i32 %414, %379
  %416 = sext i32 %415 to i64
  %417 = getelementptr inbounds float, float addrspace(1)* %0, i64 %416
  %418 = bitcast float addrspace(1)* %417 to i32 addrspace(1)*
  %419 = load i32, i32 addrspace(1)* %418, align 4, !tbaa !5
  %420 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 %379
  %421 = bitcast float addrspace(3)* %420 to i32 addrspace(3)*
  store i32 %419, i32 addrspace(3)* %421, align 4, !tbaa !5
  %422 = add nsw i32 %414, %1
  %423 = add nsw i32 %422, %379
  %424 = sext i32 %423 to i64
  %425 = getelementptr inbounds float, float addrspace(1)* %0, i64 %424
  %426 = bitcast float addrspace(1)* %425 to i32 addrspace(1)*
  %427 = load i32, i32 addrspace(1)* %426, align 4, !tbaa !5
  %428 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 %379
  %429 = bitcast float addrspace(3)* %428 to i32 addrspace(3)*
  store i32 %427, i32 addrspace(3)* %429, align 4, !tbaa !5
  %430 = add nsw i32 %422, %1
  %431 = add nsw i32 %430, %379
  %432 = sext i32 %431 to i64
  %433 = getelementptr inbounds float, float addrspace(1)* %0, i64 %432
  %434 = bitcast float addrspace(1)* %433 to i32 addrspace(1)*
  %435 = load i32, i32 addrspace(1)* %434, align 4, !tbaa !5
  %436 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 %379
  %437 = bitcast float addrspace(3)* %436 to i32 addrspace(3)*
  store i32 %435, i32 addrspace(3)* %437, align 4, !tbaa !5
  %438 = add nsw i32 %430, %1
  %439 = add nsw i32 %438, %379
  %440 = sext i32 %439 to i64
  %441 = getelementptr inbounds float, float addrspace(1)* %0, i64 %440
  %442 = bitcast float addrspace(1)* %441 to i32 addrspace(1)*
  %443 = load i32, i32 addrspace(1)* %442, align 4, !tbaa !5
  %444 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 %379
  %445 = bitcast float addrspace(3)* %444 to i32 addrspace(3)*
  store i32 %443, i32 addrspace(3)* %445, align 4, !tbaa !5
  %446 = add nsw i32 %438, %1
  %447 = add nsw i32 %446, %379
  %448 = sext i32 %447 to i64
  %449 = getelementptr inbounds float, float addrspace(1)* %0, i64 %448
  %450 = bitcast float addrspace(1)* %449 to i32 addrspace(1)*
  %451 = load i32, i32 addrspace(1)* %450, align 4, !tbaa !5
  %452 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 %379
  %453 = bitcast float addrspace(3)* %452 to i32 addrspace(3)*
  store i32 %451, i32 addrspace(3)* %453, align 4, !tbaa !5
  %454 = add nsw i32 %446, %1
  %455 = add nsw i32 %454, %379
  %456 = sext i32 %455 to i64
  %457 = getelementptr inbounds float, float addrspace(1)* %0, i64 %456
  %458 = bitcast float addrspace(1)* %457 to i32 addrspace(1)*
  %459 = load i32, i32 addrspace(1)* %458, align 4, !tbaa !5
  %460 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 %379
  %461 = bitcast float addrspace(3)* %460 to i32 addrspace(3)*
  store i32 %459, i32 addrspace(3)* %461, align 4, !tbaa !5
  %462 = add nsw i32 %454, %1
  %463 = add nsw i32 %462, %379
  %464 = sext i32 %463 to i64
  %465 = getelementptr inbounds float, float addrspace(1)* %0, i64 %464
  %466 = bitcast float addrspace(1)* %465 to i32 addrspace(1)*
  %467 = load i32, i32 addrspace(1)* %466, align 4, !tbaa !5
  %468 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 %379
  %469 = bitcast float addrspace(3)* %468 to i32 addrspace(3)*
  store i32 %467, i32 addrspace(3)* %469, align 4, !tbaa !5
  %470 = add nsw i32 %462, %1
  %471 = add nsw i32 %470, %379
  %472 = sext i32 %471 to i64
  %473 = getelementptr inbounds float, float addrspace(1)* %0, i64 %472
  %474 = bitcast float addrspace(1)* %473 to i32 addrspace(1)*
  %475 = load i32, i32 addrspace(1)* %474, align 4, !tbaa !5
  %476 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 %379
  %477 = bitcast float addrspace(3)* %476 to i32 addrspace(3)*
  store i32 %475, i32 addrspace(3)* %477, align 4, !tbaa !5
  %478 = add nsw i32 %470, %1
  %479 = add nsw i32 %478, %379
  %480 = sext i32 %479 to i64
  %481 = getelementptr inbounds float, float addrspace(1)* %0, i64 %480
  %482 = bitcast float addrspace(1)* %481 to i32 addrspace(1)*
  %483 = load i32, i32 addrspace(1)* %482, align 4, !tbaa !5
  %484 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 %379
  %485 = bitcast float addrspace(3)* %484 to i32 addrspace(3)*
  store i32 %483, i32 addrspace(3)* %485, align 4, !tbaa !5
  %486 = add nsw i32 %478, %1
  %487 = add nsw i32 %486, %379
  %488 = sext i32 %487 to i64
  %489 = getelementptr inbounds float, float addrspace(1)* %0, i64 %488
  %490 = bitcast float addrspace(1)* %489 to i32 addrspace(1)*
  %491 = load i32, i32 addrspace(1)* %490, align 4, !tbaa !5
  %492 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 %379
  %493 = bitcast float addrspace(3)* %492 to i32 addrspace(3)*
  store i32 %491, i32 addrspace(3)* %493, align 4, !tbaa !5
  %494 = add nsw i32 %486, %1
  %495 = add nsw i32 %494, %379
  %496 = sext i32 %495 to i64
  %497 = getelementptr inbounds float, float addrspace(1)* %0, i64 %496
  %498 = bitcast float addrspace(1)* %497 to i32 addrspace(1)*
  %499 = load i32, i32 addrspace(1)* %498, align 4, !tbaa !5
  %500 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 %379
  %501 = bitcast float addrspace(3)* %500 to i32 addrspace(3)*
  store i32 %499, i32 addrspace(3)* %501, align 4, !tbaa !5
  %502 = add nsw i32 %494, %1
  %503 = add nsw i32 %502, %379
  %504 = sext i32 %503 to i64
  %505 = getelementptr inbounds float, float addrspace(1)* %0, i64 %504
  %506 = bitcast float addrspace(1)* %505 to i32 addrspace(1)*
  %507 = load i32, i32 addrspace(1)* %506, align 4, !tbaa !5
  %508 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 %379
  %509 = bitcast float addrspace(3)* %508 to i32 addrspace(3)*
  store i32 %507, i32 addrspace(3)* %509, align 4, !tbaa !5
  %510 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %511 = shl i32 %510, 5
  %512 = add i32 %2, 32
  %513 = add i32 %512, %511
  %514 = mul i32 %513, %1
  %515 = add i32 %514, %2
  %516 = add nsw i32 %515, %379
  %517 = sext i32 %516 to i64
  %518 = getelementptr inbounds float, float addrspace(1)* %0, i64 %517
  %519 = bitcast float addrspace(1)* %518 to i32 addrspace(1)*
  %520 = load i32, i32 addrspace(1)* %519, align 4, !tbaa !5
  %521 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 0, i32 %379
  %522 = bitcast float addrspace(3)* %521 to i32 addrspace(3)*
  store i32 %520, i32 addrspace(3)* %522, align 4, !tbaa !5
  %523 = add nsw i32 %515, %1
  %524 = add nsw i32 %523, %379
  %525 = sext i32 %524 to i64
  %526 = getelementptr inbounds float, float addrspace(1)* %0, i64 %525
  %527 = bitcast float addrspace(1)* %526 to i32 addrspace(1)*
  %528 = load i32, i32 addrspace(1)* %527, align 4, !tbaa !5
  %529 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 1, i32 %379
  %530 = bitcast float addrspace(3)* %529 to i32 addrspace(3)*
  store i32 %528, i32 addrspace(3)* %530, align 4, !tbaa !5
  %531 = add nsw i32 %523, %1
  %532 = add nsw i32 %531, %379
  %533 = sext i32 %532 to i64
  %534 = getelementptr inbounds float, float addrspace(1)* %0, i64 %533
  %535 = bitcast float addrspace(1)* %534 to i32 addrspace(1)*
  %536 = load i32, i32 addrspace(1)* %535, align 4, !tbaa !5
  %537 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 2, i32 %379
  %538 = bitcast float addrspace(3)* %537 to i32 addrspace(3)*
  store i32 %536, i32 addrspace(3)* %538, align 4, !tbaa !5
  %539 = add nsw i32 %531, %1
  %540 = add nsw i32 %539, %379
  %541 = sext i32 %540 to i64
  %542 = getelementptr inbounds float, float addrspace(1)* %0, i64 %541
  %543 = bitcast float addrspace(1)* %542 to i32 addrspace(1)*
  %544 = load i32, i32 addrspace(1)* %543, align 4, !tbaa !5
  %545 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 3, i32 %379
  %546 = bitcast float addrspace(3)* %545 to i32 addrspace(3)*
  store i32 %544, i32 addrspace(3)* %546, align 4, !tbaa !5
  %547 = add nsw i32 %539, %1
  %548 = add nsw i32 %547, %379
  %549 = sext i32 %548 to i64
  %550 = getelementptr inbounds float, float addrspace(1)* %0, i64 %549
  %551 = bitcast float addrspace(1)* %550 to i32 addrspace(1)*
  %552 = load i32, i32 addrspace(1)* %551, align 4, !tbaa !5
  %553 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 4, i32 %379
  %554 = bitcast float addrspace(3)* %553 to i32 addrspace(3)*
  store i32 %552, i32 addrspace(3)* %554, align 4, !tbaa !5
  %555 = add nsw i32 %547, %1
  %556 = add nsw i32 %555, %379
  %557 = sext i32 %556 to i64
  %558 = getelementptr inbounds float, float addrspace(1)* %0, i64 %557
  %559 = bitcast float addrspace(1)* %558 to i32 addrspace(1)*
  %560 = load i32, i32 addrspace(1)* %559, align 4, !tbaa !5
  %561 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 5, i32 %379
  %562 = bitcast float addrspace(3)* %561 to i32 addrspace(3)*
  store i32 %560, i32 addrspace(3)* %562, align 4, !tbaa !5
  %563 = add nsw i32 %555, %1
  %564 = add nsw i32 %563, %379
  %565 = sext i32 %564 to i64
  %566 = getelementptr inbounds float, float addrspace(1)* %0, i64 %565
  %567 = bitcast float addrspace(1)* %566 to i32 addrspace(1)*
  %568 = load i32, i32 addrspace(1)* %567, align 4, !tbaa !5
  %569 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 6, i32 %379
  %570 = bitcast float addrspace(3)* %569 to i32 addrspace(3)*
  store i32 %568, i32 addrspace(3)* %570, align 4, !tbaa !5
  %571 = add nsw i32 %563, %1
  %572 = add nsw i32 %571, %379
  %573 = sext i32 %572 to i64
  %574 = getelementptr inbounds float, float addrspace(1)* %0, i64 %573
  %575 = bitcast float addrspace(1)* %574 to i32 addrspace(1)*
  %576 = load i32, i32 addrspace(1)* %575, align 4, !tbaa !5
  %577 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 7, i32 %379
  %578 = bitcast float addrspace(3)* %577 to i32 addrspace(3)*
  store i32 %576, i32 addrspace(3)* %578, align 4, !tbaa !5
  %579 = add nsw i32 %571, %1
  %580 = add nsw i32 %579, %379
  %581 = sext i32 %580 to i64
  %582 = getelementptr inbounds float, float addrspace(1)* %0, i64 %581
  %583 = bitcast float addrspace(1)* %582 to i32 addrspace(1)*
  %584 = load i32, i32 addrspace(1)* %583, align 4, !tbaa !5
  %585 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 8, i32 %379
  %586 = bitcast float addrspace(3)* %585 to i32 addrspace(3)*
  store i32 %584, i32 addrspace(3)* %586, align 4, !tbaa !5
  %587 = add nsw i32 %579, %1
  %588 = add nsw i32 %587, %379
  %589 = sext i32 %588 to i64
  %590 = getelementptr inbounds float, float addrspace(1)* %0, i64 %589
  %591 = bitcast float addrspace(1)* %590 to i32 addrspace(1)*
  %592 = load i32, i32 addrspace(1)* %591, align 4, !tbaa !5
  %593 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 9, i32 %379
  %594 = bitcast float addrspace(3)* %593 to i32 addrspace(3)*
  store i32 %592, i32 addrspace(3)* %594, align 4, !tbaa !5
  %595 = add nsw i32 %587, %1
  %596 = add nsw i32 %595, %379
  %597 = sext i32 %596 to i64
  %598 = getelementptr inbounds float, float addrspace(1)* %0, i64 %597
  %599 = bitcast float addrspace(1)* %598 to i32 addrspace(1)*
  %600 = load i32, i32 addrspace(1)* %599, align 4, !tbaa !5
  %601 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 10, i32 %379
  %602 = bitcast float addrspace(3)* %601 to i32 addrspace(3)*
  store i32 %600, i32 addrspace(3)* %602, align 4, !tbaa !5
  %603 = add nsw i32 %595, %1
  %604 = add nsw i32 %603, %379
  %605 = sext i32 %604 to i64
  %606 = getelementptr inbounds float, float addrspace(1)* %0, i64 %605
  %607 = bitcast float addrspace(1)* %606 to i32 addrspace(1)*
  %608 = load i32, i32 addrspace(1)* %607, align 4, !tbaa !5
  %609 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 11, i32 %379
  %610 = bitcast float addrspace(3)* %609 to i32 addrspace(3)*
  store i32 %608, i32 addrspace(3)* %610, align 4, !tbaa !5
  %611 = add nsw i32 %603, %1
  %612 = add nsw i32 %611, %379
  %613 = sext i32 %612 to i64
  %614 = getelementptr inbounds float, float addrspace(1)* %0, i64 %613
  %615 = bitcast float addrspace(1)* %614 to i32 addrspace(1)*
  %616 = load i32, i32 addrspace(1)* %615, align 4, !tbaa !5
  %617 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 12, i32 %379
  %618 = bitcast float addrspace(3)* %617 to i32 addrspace(3)*
  store i32 %616, i32 addrspace(3)* %618, align 4, !tbaa !5
  %619 = add nsw i32 %611, %1
  %620 = add nsw i32 %619, %379
  %621 = sext i32 %620 to i64
  %622 = getelementptr inbounds float, float addrspace(1)* %0, i64 %621
  %623 = bitcast float addrspace(1)* %622 to i32 addrspace(1)*
  %624 = load i32, i32 addrspace(1)* %623, align 4, !tbaa !5
  %625 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 13, i32 %379
  %626 = bitcast float addrspace(3)* %625 to i32 addrspace(3)*
  store i32 %624, i32 addrspace(3)* %626, align 4, !tbaa !5
  %627 = add nsw i32 %619, %1
  %628 = add nsw i32 %627, %379
  %629 = sext i32 %628 to i64
  %630 = getelementptr inbounds float, float addrspace(1)* %0, i64 %629
  %631 = bitcast float addrspace(1)* %630 to i32 addrspace(1)*
  %632 = load i32, i32 addrspace(1)* %631, align 4, !tbaa !5
  %633 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 14, i32 %379
  %634 = bitcast float addrspace(3)* %633 to i32 addrspace(3)*
  store i32 %632, i32 addrspace(3)* %634, align 4, !tbaa !5
  %635 = add nsw i32 %627, %1
  %636 = add nsw i32 %635, %379
  %637 = sext i32 %636 to i64
  %638 = getelementptr inbounds float, float addrspace(1)* %0, i64 %637
  %639 = bitcast float addrspace(1)* %638 to i32 addrspace(1)*
  %640 = load i32, i32 addrspace(1)* %639, align 4, !tbaa !5
  %641 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 15, i32 %379
  %642 = bitcast float addrspace(3)* %641 to i32 addrspace(3)*
  store i32 %640, i32 addrspace(3)* %642, align 4, !tbaa !5
  %643 = add nsw i32 %635, %1
  %644 = add nsw i32 %643, %379
  %645 = sext i32 %644 to i64
  %646 = getelementptr inbounds float, float addrspace(1)* %0, i64 %645
  %647 = bitcast float addrspace(1)* %646 to i32 addrspace(1)*
  %648 = load i32, i32 addrspace(1)* %647, align 4, !tbaa !5
  %649 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 16, i32 %379
  %650 = bitcast float addrspace(3)* %649 to i32 addrspace(3)*
  store i32 %648, i32 addrspace(3)* %650, align 4, !tbaa !5
  %651 = add nsw i32 %643, %1
  %652 = add nsw i32 %651, %379
  %653 = sext i32 %652 to i64
  %654 = getelementptr inbounds float, float addrspace(1)* %0, i64 %653
  %655 = bitcast float addrspace(1)* %654 to i32 addrspace(1)*
  %656 = load i32, i32 addrspace(1)* %655, align 4, !tbaa !5
  %657 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 17, i32 %379
  %658 = bitcast float addrspace(3)* %657 to i32 addrspace(3)*
  store i32 %656, i32 addrspace(3)* %658, align 4, !tbaa !5
  %659 = add nsw i32 %651, %1
  %660 = add nsw i32 %659, %379
  %661 = sext i32 %660 to i64
  %662 = getelementptr inbounds float, float addrspace(1)* %0, i64 %661
  %663 = bitcast float addrspace(1)* %662 to i32 addrspace(1)*
  %664 = load i32, i32 addrspace(1)* %663, align 4, !tbaa !5
  %665 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 18, i32 %379
  %666 = bitcast float addrspace(3)* %665 to i32 addrspace(3)*
  store i32 %664, i32 addrspace(3)* %666, align 4, !tbaa !5
  %667 = add nsw i32 %659, %1
  %668 = add nsw i32 %667, %379
  %669 = sext i32 %668 to i64
  %670 = getelementptr inbounds float, float addrspace(1)* %0, i64 %669
  %671 = bitcast float addrspace(1)* %670 to i32 addrspace(1)*
  %672 = load i32, i32 addrspace(1)* %671, align 4, !tbaa !5
  %673 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 19, i32 %379
  %674 = bitcast float addrspace(3)* %673 to i32 addrspace(3)*
  store i32 %672, i32 addrspace(3)* %674, align 4, !tbaa !5
  %675 = add nsw i32 %667, %1
  %676 = add nsw i32 %675, %379
  %677 = sext i32 %676 to i64
  %678 = getelementptr inbounds float, float addrspace(1)* %0, i64 %677
  %679 = bitcast float addrspace(1)* %678 to i32 addrspace(1)*
  %680 = load i32, i32 addrspace(1)* %679, align 4, !tbaa !5
  %681 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 20, i32 %379
  %682 = bitcast float addrspace(3)* %681 to i32 addrspace(3)*
  store i32 %680, i32 addrspace(3)* %682, align 4, !tbaa !5
  %683 = add nsw i32 %675, %1
  %684 = add nsw i32 %683, %379
  %685 = sext i32 %684 to i64
  %686 = getelementptr inbounds float, float addrspace(1)* %0, i64 %685
  %687 = bitcast float addrspace(1)* %686 to i32 addrspace(1)*
  %688 = load i32, i32 addrspace(1)* %687, align 4, !tbaa !5
  %689 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 21, i32 %379
  %690 = bitcast float addrspace(3)* %689 to i32 addrspace(3)*
  store i32 %688, i32 addrspace(3)* %690, align 4, !tbaa !5
  %691 = add nsw i32 %683, %1
  %692 = add nsw i32 %691, %379
  %693 = sext i32 %692 to i64
  %694 = getelementptr inbounds float, float addrspace(1)* %0, i64 %693
  %695 = bitcast float addrspace(1)* %694 to i32 addrspace(1)*
  %696 = load i32, i32 addrspace(1)* %695, align 4, !tbaa !5
  %697 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 22, i32 %379
  %698 = bitcast float addrspace(3)* %697 to i32 addrspace(3)*
  store i32 %696, i32 addrspace(3)* %698, align 4, !tbaa !5
  %699 = add nsw i32 %691, %1
  %700 = add nsw i32 %699, %379
  %701 = sext i32 %700 to i64
  %702 = getelementptr inbounds float, float addrspace(1)* %0, i64 %701
  %703 = bitcast float addrspace(1)* %702 to i32 addrspace(1)*
  %704 = load i32, i32 addrspace(1)* %703, align 4, !tbaa !5
  %705 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 23, i32 %379
  %706 = bitcast float addrspace(3)* %705 to i32 addrspace(3)*
  store i32 %704, i32 addrspace(3)* %706, align 4, !tbaa !5
  %707 = add nsw i32 %699, %1
  %708 = add nsw i32 %707, %379
  %709 = sext i32 %708 to i64
  %710 = getelementptr inbounds float, float addrspace(1)* %0, i64 %709
  %711 = bitcast float addrspace(1)* %710 to i32 addrspace(1)*
  %712 = load i32, i32 addrspace(1)* %711, align 4, !tbaa !5
  %713 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 24, i32 %379
  %714 = bitcast float addrspace(3)* %713 to i32 addrspace(3)*
  store i32 %712, i32 addrspace(3)* %714, align 4, !tbaa !5
  %715 = add nsw i32 %707, %1
  %716 = add nsw i32 %715, %379
  %717 = sext i32 %716 to i64
  %718 = getelementptr inbounds float, float addrspace(1)* %0, i64 %717
  %719 = bitcast float addrspace(1)* %718 to i32 addrspace(1)*
  %720 = load i32, i32 addrspace(1)* %719, align 4, !tbaa !5
  %721 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 25, i32 %379
  %722 = bitcast float addrspace(3)* %721 to i32 addrspace(3)*
  store i32 %720, i32 addrspace(3)* %722, align 4, !tbaa !5
  %723 = add nsw i32 %715, %1
  %724 = add nsw i32 %723, %379
  %725 = sext i32 %724 to i64
  %726 = getelementptr inbounds float, float addrspace(1)* %0, i64 %725
  %727 = bitcast float addrspace(1)* %726 to i32 addrspace(1)*
  %728 = load i32, i32 addrspace(1)* %727, align 4, !tbaa !5
  %729 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 26, i32 %379
  %730 = bitcast float addrspace(3)* %729 to i32 addrspace(3)*
  store i32 %728, i32 addrspace(3)* %730, align 4, !tbaa !5
  %731 = add nsw i32 %723, %1
  %732 = add nsw i32 %731, %379
  %733 = sext i32 %732 to i64
  %734 = getelementptr inbounds float, float addrspace(1)* %0, i64 %733
  %735 = bitcast float addrspace(1)* %734 to i32 addrspace(1)*
  %736 = load i32, i32 addrspace(1)* %735, align 4, !tbaa !5
  %737 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 27, i32 %379
  %738 = bitcast float addrspace(3)* %737 to i32 addrspace(3)*
  store i32 %736, i32 addrspace(3)* %738, align 4, !tbaa !5
  %739 = add nsw i32 %731, %1
  %740 = add nsw i32 %739, %379
  %741 = sext i32 %740 to i64
  %742 = getelementptr inbounds float, float addrspace(1)* %0, i64 %741
  %743 = bitcast float addrspace(1)* %742 to i32 addrspace(1)*
  %744 = load i32, i32 addrspace(1)* %743, align 4, !tbaa !5
  %745 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 28, i32 %379
  %746 = bitcast float addrspace(3)* %745 to i32 addrspace(3)*
  store i32 %744, i32 addrspace(3)* %746, align 4, !tbaa !5
  %747 = add nsw i32 %739, %1
  %748 = add nsw i32 %747, %379
  %749 = sext i32 %748 to i64
  %750 = getelementptr inbounds float, float addrspace(1)* %0, i64 %749
  %751 = bitcast float addrspace(1)* %750 to i32 addrspace(1)*
  %752 = load i32, i32 addrspace(1)* %751, align 4, !tbaa !5
  %753 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 29, i32 %379
  %754 = bitcast float addrspace(3)* %753 to i32 addrspace(3)*
  store i32 %752, i32 addrspace(3)* %754, align 4, !tbaa !5
  %755 = add nsw i32 %747, %1
  %756 = add nsw i32 %755, %379
  %757 = sext i32 %756 to i64
  %758 = getelementptr inbounds float, float addrspace(1)* %0, i64 %757
  %759 = bitcast float addrspace(1)* %758 to i32 addrspace(1)*
  %760 = load i32, i32 addrspace(1)* %759, align 4, !tbaa !5
  %761 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 30, i32 %379
  %762 = bitcast float addrspace(3)* %761 to i32 addrspace(3)*
  store i32 %760, i32 addrspace(3)* %762, align 4, !tbaa !5
  %763 = add nsw i32 %755, %1
  %764 = add nsw i32 %763, %379
  %765 = sext i32 %764 to i64
  %766 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 31, i32 %379
  br label %767

767:                                              ; preds = %378, %7
  %768 = phi float addrspace(3)* [ %766, %378 ], [ %377, %7 ]
  %769 = phi i64 [ %765, %378 ], [ %376, %7 ]
  %770 = getelementptr inbounds float, float addrspace(1)* %0, i64 %769
  %771 = bitcast float addrspace(1)* %770 to i32 addrspace(1)*
  %772 = load i32, i32 addrspace(1)* %771, align 4, !tbaa !5
  %773 = bitcast float addrspace(3)* %768 to i32 addrspace(3)*
  store i32 %772, i32 addrspace(3)* %773, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %6, label %774, label %3317

774:                                              ; preds = %767
  %775 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %776 = load float, float addrspace(3)* %775, align 4, !tbaa !5
  %777 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 0), align 16, !tbaa !5
  %778 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %779 = load float, float addrspace(3)* %778, align 4, !tbaa !5
  %780 = fmul contract float %777, %779
  %781 = fsub contract float %776, %780
  store float %781, float addrspace(3)* %775, align 4, !tbaa !5
  %782 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %783 = load float, float addrspace(3)* %782, align 4, !tbaa !5
  %784 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 0), align 16, !tbaa !5
  %785 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %786 = load float, float addrspace(3)* %785, align 4, !tbaa !5
  %787 = fmul contract float %784, %786
  %788 = fsub contract float %783, %787
  store float %788, float addrspace(3)* %782, align 4, !tbaa !5
  %789 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 1), align 4, !tbaa !5
  %790 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %791 = load float, float addrspace(3)* %790, align 4, !tbaa !5
  %792 = fmul contract float %789, %791
  %793 = fsub contract float %788, %792
  store float %793, float addrspace(3)* %782, align 4, !tbaa !5
  %794 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %795 = load float, float addrspace(3)* %794, align 4, !tbaa !5
  %796 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 0), align 16, !tbaa !5
  %797 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %798 = load float, float addrspace(3)* %797, align 4, !tbaa !5
  %799 = fmul contract float %796, %798
  %800 = fsub contract float %795, %799
  store float %800, float addrspace(3)* %794, align 4, !tbaa !5
  %801 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 1), align 4, !tbaa !5
  %802 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %803 = load float, float addrspace(3)* %802, align 4, !tbaa !5
  %804 = fmul contract float %801, %803
  %805 = fsub contract float %800, %804
  store float %805, float addrspace(3)* %794, align 4, !tbaa !5
  %806 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 2), align 8, !tbaa !5
  %807 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %808 = load float, float addrspace(3)* %807, align 4, !tbaa !5
  %809 = fmul contract float %806, %808
  %810 = fsub contract float %805, %809
  store float %810, float addrspace(3)* %794, align 4, !tbaa !5
  %811 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %812 = load float, float addrspace(3)* %811, align 4, !tbaa !5
  %813 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 0), align 16, !tbaa !5
  %814 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %815 = load float, float addrspace(3)* %814, align 4, !tbaa !5
  %816 = fmul contract float %813, %815
  %817 = fsub contract float %812, %816
  store float %817, float addrspace(3)* %811, align 4, !tbaa !5
  %818 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 1), align 4, !tbaa !5
  %819 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %820 = load float, float addrspace(3)* %819, align 4, !tbaa !5
  %821 = fmul contract float %818, %820
  %822 = fsub contract float %817, %821
  store float %822, float addrspace(3)* %811, align 4, !tbaa !5
  %823 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 2), align 8, !tbaa !5
  %824 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %825 = load float, float addrspace(3)* %824, align 4, !tbaa !5
  %826 = fmul contract float %823, %825
  %827 = fsub contract float %822, %826
  store float %827, float addrspace(3)* %811, align 4, !tbaa !5
  %828 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 3), align 4, !tbaa !5
  %829 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %830 = load float, float addrspace(3)* %829, align 4, !tbaa !5
  %831 = fmul contract float %828, %830
  %832 = fsub contract float %827, %831
  store float %832, float addrspace(3)* %811, align 4, !tbaa !5
  %833 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %834 = load float, float addrspace(3)* %833, align 4, !tbaa !5
  %835 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 0), align 16, !tbaa !5
  %836 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %837 = load float, float addrspace(3)* %836, align 4, !tbaa !5
  %838 = fmul contract float %835, %837
  %839 = fsub contract float %834, %838
  store float %839, float addrspace(3)* %833, align 4, !tbaa !5
  %840 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 1), align 4, !tbaa !5
  %841 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %842 = load float, float addrspace(3)* %841, align 4, !tbaa !5
  %843 = fmul contract float %840, %842
  %844 = fsub contract float %839, %843
  store float %844, float addrspace(3)* %833, align 4, !tbaa !5
  %845 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 2), align 8, !tbaa !5
  %846 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %847 = load float, float addrspace(3)* %846, align 4, !tbaa !5
  %848 = fmul contract float %845, %847
  %849 = fsub contract float %844, %848
  store float %849, float addrspace(3)* %833, align 4, !tbaa !5
  %850 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 3), align 4, !tbaa !5
  %851 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %852 = load float, float addrspace(3)* %851, align 4, !tbaa !5
  %853 = fmul contract float %850, %852
  %854 = fsub contract float %849, %853
  store float %854, float addrspace(3)* %833, align 4, !tbaa !5
  %855 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 4), align 16, !tbaa !5
  %856 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %857 = load float, float addrspace(3)* %856, align 4, !tbaa !5
  %858 = fmul contract float %855, %857
  %859 = fsub contract float %854, %858
  store float %859, float addrspace(3)* %833, align 4, !tbaa !5
  %860 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %861 = load float, float addrspace(3)* %860, align 4, !tbaa !5
  %862 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 0), align 16, !tbaa !5
  %863 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %864 = load float, float addrspace(3)* %863, align 4, !tbaa !5
  %865 = fmul contract float %862, %864
  %866 = fsub contract float %861, %865
  store float %866, float addrspace(3)* %860, align 4, !tbaa !5
  %867 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 1), align 4, !tbaa !5
  %868 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %869 = load float, float addrspace(3)* %868, align 4, !tbaa !5
  %870 = fmul contract float %867, %869
  %871 = fsub contract float %866, %870
  store float %871, float addrspace(3)* %860, align 4, !tbaa !5
  %872 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 2), align 8, !tbaa !5
  %873 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %874 = load float, float addrspace(3)* %873, align 4, !tbaa !5
  %875 = fmul contract float %872, %874
  %876 = fsub contract float %871, %875
  store float %876, float addrspace(3)* %860, align 4, !tbaa !5
  %877 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 3), align 4, !tbaa !5
  %878 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %879 = load float, float addrspace(3)* %878, align 4, !tbaa !5
  %880 = fmul contract float %877, %879
  %881 = fsub contract float %876, %880
  store float %881, float addrspace(3)* %860, align 4, !tbaa !5
  %882 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 4), align 16, !tbaa !5
  %883 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %884 = load float, float addrspace(3)* %883, align 4, !tbaa !5
  %885 = fmul contract float %882, %884
  %886 = fsub contract float %881, %885
  store float %886, float addrspace(3)* %860, align 4, !tbaa !5
  %887 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 5), align 4, !tbaa !5
  %888 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %889 = load float, float addrspace(3)* %888, align 4, !tbaa !5
  %890 = fmul contract float %887, %889
  %891 = fsub contract float %886, %890
  store float %891, float addrspace(3)* %860, align 4, !tbaa !5
  %892 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %893 = load float, float addrspace(3)* %892, align 4, !tbaa !5
  %894 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 0), align 16, !tbaa !5
  %895 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %896 = load float, float addrspace(3)* %895, align 4, !tbaa !5
  %897 = fmul contract float %894, %896
  %898 = fsub contract float %893, %897
  store float %898, float addrspace(3)* %892, align 4, !tbaa !5
  %899 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 1), align 4, !tbaa !5
  %900 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %901 = load float, float addrspace(3)* %900, align 4, !tbaa !5
  %902 = fmul contract float %899, %901
  %903 = fsub contract float %898, %902
  store float %903, float addrspace(3)* %892, align 4, !tbaa !5
  %904 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 2), align 8, !tbaa !5
  %905 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %906 = load float, float addrspace(3)* %905, align 4, !tbaa !5
  %907 = fmul contract float %904, %906
  %908 = fsub contract float %903, %907
  store float %908, float addrspace(3)* %892, align 4, !tbaa !5
  %909 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 3), align 4, !tbaa !5
  %910 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %911 = load float, float addrspace(3)* %910, align 4, !tbaa !5
  %912 = fmul contract float %909, %911
  %913 = fsub contract float %908, %912
  store float %913, float addrspace(3)* %892, align 4, !tbaa !5
  %914 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 4), align 16, !tbaa !5
  %915 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %916 = load float, float addrspace(3)* %915, align 4, !tbaa !5
  %917 = fmul contract float %914, %916
  %918 = fsub contract float %913, %917
  store float %918, float addrspace(3)* %892, align 4, !tbaa !5
  %919 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 5), align 4, !tbaa !5
  %920 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %921 = load float, float addrspace(3)* %920, align 4, !tbaa !5
  %922 = fmul contract float %919, %921
  %923 = fsub contract float %918, %922
  store float %923, float addrspace(3)* %892, align 4, !tbaa !5
  %924 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 6), align 8, !tbaa !5
  %925 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %926 = load float, float addrspace(3)* %925, align 4, !tbaa !5
  %927 = fmul contract float %924, %926
  %928 = fsub contract float %923, %927
  store float %928, float addrspace(3)* %892, align 4, !tbaa !5
  %929 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %930 = load float, float addrspace(3)* %929, align 4, !tbaa !5
  %931 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 0), align 16, !tbaa !5
  %932 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %933 = load float, float addrspace(3)* %932, align 4, !tbaa !5
  %934 = fmul contract float %931, %933
  %935 = fsub contract float %930, %934
  store float %935, float addrspace(3)* %929, align 4, !tbaa !5
  %936 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 1), align 4, !tbaa !5
  %937 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %938 = load float, float addrspace(3)* %937, align 4, !tbaa !5
  %939 = fmul contract float %936, %938
  %940 = fsub contract float %935, %939
  store float %940, float addrspace(3)* %929, align 4, !tbaa !5
  %941 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 2), align 8, !tbaa !5
  %942 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %943 = load float, float addrspace(3)* %942, align 4, !tbaa !5
  %944 = fmul contract float %941, %943
  %945 = fsub contract float %940, %944
  store float %945, float addrspace(3)* %929, align 4, !tbaa !5
  %946 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 3), align 4, !tbaa !5
  %947 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %948 = load float, float addrspace(3)* %947, align 4, !tbaa !5
  %949 = fmul contract float %946, %948
  %950 = fsub contract float %945, %949
  store float %950, float addrspace(3)* %929, align 4, !tbaa !5
  %951 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 4), align 16, !tbaa !5
  %952 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %953 = load float, float addrspace(3)* %952, align 4, !tbaa !5
  %954 = fmul contract float %951, %953
  %955 = fsub contract float %950, %954
  store float %955, float addrspace(3)* %929, align 4, !tbaa !5
  %956 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 5), align 4, !tbaa !5
  %957 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %958 = load float, float addrspace(3)* %957, align 4, !tbaa !5
  %959 = fmul contract float %956, %958
  %960 = fsub contract float %955, %959
  store float %960, float addrspace(3)* %929, align 4, !tbaa !5
  %961 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 6), align 8, !tbaa !5
  %962 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %963 = load float, float addrspace(3)* %962, align 4, !tbaa !5
  %964 = fmul contract float %961, %963
  %965 = fsub contract float %960, %964
  store float %965, float addrspace(3)* %929, align 4, !tbaa !5
  %966 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 7), align 4, !tbaa !5
  %967 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %968 = load float, float addrspace(3)* %967, align 4, !tbaa !5
  %969 = fmul contract float %966, %968
  %970 = fsub contract float %965, %969
  store float %970, float addrspace(3)* %929, align 4, !tbaa !5
  %971 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %972 = load float, float addrspace(3)* %971, align 4, !tbaa !5
  %973 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 0), align 16, !tbaa !5
  %974 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %975 = load float, float addrspace(3)* %974, align 4, !tbaa !5
  %976 = fmul contract float %973, %975
  %977 = fsub contract float %972, %976
  store float %977, float addrspace(3)* %971, align 4, !tbaa !5
  %978 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 1), align 4, !tbaa !5
  %979 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %980 = load float, float addrspace(3)* %979, align 4, !tbaa !5
  %981 = fmul contract float %978, %980
  %982 = fsub contract float %977, %981
  store float %982, float addrspace(3)* %971, align 4, !tbaa !5
  %983 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 2), align 8, !tbaa !5
  %984 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %985 = load float, float addrspace(3)* %984, align 4, !tbaa !5
  %986 = fmul contract float %983, %985
  %987 = fsub contract float %982, %986
  store float %987, float addrspace(3)* %971, align 4, !tbaa !5
  %988 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 3), align 4, !tbaa !5
  %989 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %990 = load float, float addrspace(3)* %989, align 4, !tbaa !5
  %991 = fmul contract float %988, %990
  %992 = fsub contract float %987, %991
  store float %992, float addrspace(3)* %971, align 4, !tbaa !5
  %993 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 4), align 16, !tbaa !5
  %994 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %995 = load float, float addrspace(3)* %994, align 4, !tbaa !5
  %996 = fmul contract float %993, %995
  %997 = fsub contract float %992, %996
  store float %997, float addrspace(3)* %971, align 4, !tbaa !5
  %998 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 5), align 4, !tbaa !5
  %999 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1000 = load float, float addrspace(3)* %999, align 4, !tbaa !5
  %1001 = fmul contract float %998, %1000
  %1002 = fsub contract float %997, %1001
  store float %1002, float addrspace(3)* %971, align 4, !tbaa !5
  %1003 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 6), align 8, !tbaa !5
  %1004 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1005 = load float, float addrspace(3)* %1004, align 4, !tbaa !5
  %1006 = fmul contract float %1003, %1005
  %1007 = fsub contract float %1002, %1006
  store float %1007, float addrspace(3)* %971, align 4, !tbaa !5
  %1008 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 7), align 4, !tbaa !5
  %1009 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1010 = load float, float addrspace(3)* %1009, align 4, !tbaa !5
  %1011 = fmul contract float %1008, %1010
  %1012 = fsub contract float %1007, %1011
  store float %1012, float addrspace(3)* %971, align 4, !tbaa !5
  %1013 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 8), align 16, !tbaa !5
  %1014 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1015 = load float, float addrspace(3)* %1014, align 4, !tbaa !5
  %1016 = fmul contract float %1013, %1015
  %1017 = fsub contract float %1012, %1016
  store float %1017, float addrspace(3)* %971, align 4, !tbaa !5
  %1018 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1019 = load float, float addrspace(3)* %1018, align 4, !tbaa !5
  %1020 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 0), align 16, !tbaa !5
  %1021 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1022 = load float, float addrspace(3)* %1021, align 4, !tbaa !5
  %1023 = fmul contract float %1020, %1022
  %1024 = fsub contract float %1019, %1023
  store float %1024, float addrspace(3)* %1018, align 4, !tbaa !5
  %1025 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 1), align 4, !tbaa !5
  %1026 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1027 = load float, float addrspace(3)* %1026, align 4, !tbaa !5
  %1028 = fmul contract float %1025, %1027
  %1029 = fsub contract float %1024, %1028
  store float %1029, float addrspace(3)* %1018, align 4, !tbaa !5
  %1030 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 2), align 8, !tbaa !5
  %1031 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1032 = load float, float addrspace(3)* %1031, align 4, !tbaa !5
  %1033 = fmul contract float %1030, %1032
  %1034 = fsub contract float %1029, %1033
  store float %1034, float addrspace(3)* %1018, align 4, !tbaa !5
  %1035 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 3), align 4, !tbaa !5
  %1036 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1037 = load float, float addrspace(3)* %1036, align 4, !tbaa !5
  %1038 = fmul contract float %1035, %1037
  %1039 = fsub contract float %1034, %1038
  store float %1039, float addrspace(3)* %1018, align 4, !tbaa !5
  %1040 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 4), align 16, !tbaa !5
  %1041 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1042 = load float, float addrspace(3)* %1041, align 4, !tbaa !5
  %1043 = fmul contract float %1040, %1042
  %1044 = fsub contract float %1039, %1043
  store float %1044, float addrspace(3)* %1018, align 4, !tbaa !5
  %1045 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 5), align 4, !tbaa !5
  %1046 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1047 = load float, float addrspace(3)* %1046, align 4, !tbaa !5
  %1048 = fmul contract float %1045, %1047
  %1049 = fsub contract float %1044, %1048
  store float %1049, float addrspace(3)* %1018, align 4, !tbaa !5
  %1050 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 6), align 8, !tbaa !5
  %1051 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1052 = load float, float addrspace(3)* %1051, align 4, !tbaa !5
  %1053 = fmul contract float %1050, %1052
  %1054 = fsub contract float %1049, %1053
  store float %1054, float addrspace(3)* %1018, align 4, !tbaa !5
  %1055 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 7), align 4, !tbaa !5
  %1056 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1057 = load float, float addrspace(3)* %1056, align 4, !tbaa !5
  %1058 = fmul contract float %1055, %1057
  %1059 = fsub contract float %1054, %1058
  store float %1059, float addrspace(3)* %1018, align 4, !tbaa !5
  %1060 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 8), align 16, !tbaa !5
  %1061 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1062 = load float, float addrspace(3)* %1061, align 4, !tbaa !5
  %1063 = fmul contract float %1060, %1062
  %1064 = fsub contract float %1059, %1063
  store float %1064, float addrspace(3)* %1018, align 4, !tbaa !5
  %1065 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 9), align 4, !tbaa !5
  %1066 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1067 = load float, float addrspace(3)* %1066, align 4, !tbaa !5
  %1068 = fmul contract float %1065, %1067
  %1069 = fsub contract float %1064, %1068
  store float %1069, float addrspace(3)* %1018, align 4, !tbaa !5
  %1070 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1071 = load float, float addrspace(3)* %1070, align 4, !tbaa !5
  %1072 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 0), align 16, !tbaa !5
  %1073 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1074 = load float, float addrspace(3)* %1073, align 4, !tbaa !5
  %1075 = fmul contract float %1072, %1074
  %1076 = fsub contract float %1071, %1075
  store float %1076, float addrspace(3)* %1070, align 4, !tbaa !5
  %1077 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 1), align 4, !tbaa !5
  %1078 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1079 = load float, float addrspace(3)* %1078, align 4, !tbaa !5
  %1080 = fmul contract float %1077, %1079
  %1081 = fsub contract float %1076, %1080
  store float %1081, float addrspace(3)* %1070, align 4, !tbaa !5
  %1082 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 2), align 8, !tbaa !5
  %1083 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1084 = load float, float addrspace(3)* %1083, align 4, !tbaa !5
  %1085 = fmul contract float %1082, %1084
  %1086 = fsub contract float %1081, %1085
  store float %1086, float addrspace(3)* %1070, align 4, !tbaa !5
  %1087 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 3), align 4, !tbaa !5
  %1088 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1089 = load float, float addrspace(3)* %1088, align 4, !tbaa !5
  %1090 = fmul contract float %1087, %1089
  %1091 = fsub contract float %1086, %1090
  store float %1091, float addrspace(3)* %1070, align 4, !tbaa !5
  %1092 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 4), align 16, !tbaa !5
  %1093 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1094 = load float, float addrspace(3)* %1093, align 4, !tbaa !5
  %1095 = fmul contract float %1092, %1094
  %1096 = fsub contract float %1091, %1095
  store float %1096, float addrspace(3)* %1070, align 4, !tbaa !5
  %1097 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 5), align 4, !tbaa !5
  %1098 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1099 = load float, float addrspace(3)* %1098, align 4, !tbaa !5
  %1100 = fmul contract float %1097, %1099
  %1101 = fsub contract float %1096, %1100
  store float %1101, float addrspace(3)* %1070, align 4, !tbaa !5
  %1102 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 6), align 8, !tbaa !5
  %1103 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1104 = load float, float addrspace(3)* %1103, align 4, !tbaa !5
  %1105 = fmul contract float %1102, %1104
  %1106 = fsub contract float %1101, %1105
  store float %1106, float addrspace(3)* %1070, align 4, !tbaa !5
  %1107 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 7), align 4, !tbaa !5
  %1108 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1109 = load float, float addrspace(3)* %1108, align 4, !tbaa !5
  %1110 = fmul contract float %1107, %1109
  %1111 = fsub contract float %1106, %1110
  store float %1111, float addrspace(3)* %1070, align 4, !tbaa !5
  %1112 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 8), align 16, !tbaa !5
  %1113 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1114 = load float, float addrspace(3)* %1113, align 4, !tbaa !5
  %1115 = fmul contract float %1112, %1114
  %1116 = fsub contract float %1111, %1115
  store float %1116, float addrspace(3)* %1070, align 4, !tbaa !5
  %1117 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 9), align 4, !tbaa !5
  %1118 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1119 = load float, float addrspace(3)* %1118, align 4, !tbaa !5
  %1120 = fmul contract float %1117, %1119
  %1121 = fsub contract float %1116, %1120
  store float %1121, float addrspace(3)* %1070, align 4, !tbaa !5
  %1122 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 10), align 8, !tbaa !5
  %1123 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1124 = load float, float addrspace(3)* %1123, align 4, !tbaa !5
  %1125 = fmul contract float %1122, %1124
  %1126 = fsub contract float %1121, %1125
  store float %1126, float addrspace(3)* %1070, align 4, !tbaa !5
  %1127 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1128 = load float, float addrspace(3)* %1127, align 4, !tbaa !5
  %1129 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 0), align 16, !tbaa !5
  %1130 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1131 = load float, float addrspace(3)* %1130, align 4, !tbaa !5
  %1132 = fmul contract float %1129, %1131
  %1133 = fsub contract float %1128, %1132
  store float %1133, float addrspace(3)* %1127, align 4, !tbaa !5
  %1134 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 1), align 4, !tbaa !5
  %1135 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1136 = load float, float addrspace(3)* %1135, align 4, !tbaa !5
  %1137 = fmul contract float %1134, %1136
  %1138 = fsub contract float %1133, %1137
  store float %1138, float addrspace(3)* %1127, align 4, !tbaa !5
  %1139 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 2), align 8, !tbaa !5
  %1140 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1141 = load float, float addrspace(3)* %1140, align 4, !tbaa !5
  %1142 = fmul contract float %1139, %1141
  %1143 = fsub contract float %1138, %1142
  store float %1143, float addrspace(3)* %1127, align 4, !tbaa !5
  %1144 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 3), align 4, !tbaa !5
  %1145 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1146 = load float, float addrspace(3)* %1145, align 4, !tbaa !5
  %1147 = fmul contract float %1144, %1146
  %1148 = fsub contract float %1143, %1147
  store float %1148, float addrspace(3)* %1127, align 4, !tbaa !5
  %1149 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 4), align 16, !tbaa !5
  %1150 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1151 = load float, float addrspace(3)* %1150, align 4, !tbaa !5
  %1152 = fmul contract float %1149, %1151
  %1153 = fsub contract float %1148, %1152
  store float %1153, float addrspace(3)* %1127, align 4, !tbaa !5
  %1154 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 5), align 4, !tbaa !5
  %1155 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1156 = load float, float addrspace(3)* %1155, align 4, !tbaa !5
  %1157 = fmul contract float %1154, %1156
  %1158 = fsub contract float %1153, %1157
  store float %1158, float addrspace(3)* %1127, align 4, !tbaa !5
  %1159 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 6), align 8, !tbaa !5
  %1160 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1161 = load float, float addrspace(3)* %1160, align 4, !tbaa !5
  %1162 = fmul contract float %1159, %1161
  %1163 = fsub contract float %1158, %1162
  store float %1163, float addrspace(3)* %1127, align 4, !tbaa !5
  %1164 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 7), align 4, !tbaa !5
  %1165 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1166 = load float, float addrspace(3)* %1165, align 4, !tbaa !5
  %1167 = fmul contract float %1164, %1166
  %1168 = fsub contract float %1163, %1167
  store float %1168, float addrspace(3)* %1127, align 4, !tbaa !5
  %1169 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 8), align 16, !tbaa !5
  %1170 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1171 = load float, float addrspace(3)* %1170, align 4, !tbaa !5
  %1172 = fmul contract float %1169, %1171
  %1173 = fsub contract float %1168, %1172
  store float %1173, float addrspace(3)* %1127, align 4, !tbaa !5
  %1174 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 9), align 4, !tbaa !5
  %1175 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1176 = load float, float addrspace(3)* %1175, align 4, !tbaa !5
  %1177 = fmul contract float %1174, %1176
  %1178 = fsub contract float %1173, %1177
  store float %1178, float addrspace(3)* %1127, align 4, !tbaa !5
  %1179 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 10), align 8, !tbaa !5
  %1180 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1181 = load float, float addrspace(3)* %1180, align 4, !tbaa !5
  %1182 = fmul contract float %1179, %1181
  %1183 = fsub contract float %1178, %1182
  store float %1183, float addrspace(3)* %1127, align 4, !tbaa !5
  %1184 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 11), align 4, !tbaa !5
  %1185 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1186 = load float, float addrspace(3)* %1185, align 4, !tbaa !5
  %1187 = fmul contract float %1184, %1186
  %1188 = fsub contract float %1183, %1187
  store float %1188, float addrspace(3)* %1127, align 4, !tbaa !5
  %1189 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1190 = load float, float addrspace(3)* %1189, align 4, !tbaa !5
  %1191 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 0), align 16, !tbaa !5
  %1192 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1193 = load float, float addrspace(3)* %1192, align 4, !tbaa !5
  %1194 = fmul contract float %1191, %1193
  %1195 = fsub contract float %1190, %1194
  store float %1195, float addrspace(3)* %1189, align 4, !tbaa !5
  %1196 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 1), align 4, !tbaa !5
  %1197 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1198 = load float, float addrspace(3)* %1197, align 4, !tbaa !5
  %1199 = fmul contract float %1196, %1198
  %1200 = fsub contract float %1195, %1199
  store float %1200, float addrspace(3)* %1189, align 4, !tbaa !5
  %1201 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 2), align 8, !tbaa !5
  %1202 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1203 = load float, float addrspace(3)* %1202, align 4, !tbaa !5
  %1204 = fmul contract float %1201, %1203
  %1205 = fsub contract float %1200, %1204
  store float %1205, float addrspace(3)* %1189, align 4, !tbaa !5
  %1206 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 3), align 4, !tbaa !5
  %1207 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1208 = load float, float addrspace(3)* %1207, align 4, !tbaa !5
  %1209 = fmul contract float %1206, %1208
  %1210 = fsub contract float %1205, %1209
  store float %1210, float addrspace(3)* %1189, align 4, !tbaa !5
  %1211 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 4), align 16, !tbaa !5
  %1212 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1213 = load float, float addrspace(3)* %1212, align 4, !tbaa !5
  %1214 = fmul contract float %1211, %1213
  %1215 = fsub contract float %1210, %1214
  store float %1215, float addrspace(3)* %1189, align 4, !tbaa !5
  %1216 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 5), align 4, !tbaa !5
  %1217 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1218 = load float, float addrspace(3)* %1217, align 4, !tbaa !5
  %1219 = fmul contract float %1216, %1218
  %1220 = fsub contract float %1215, %1219
  store float %1220, float addrspace(3)* %1189, align 4, !tbaa !5
  %1221 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 6), align 8, !tbaa !5
  %1222 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1223 = load float, float addrspace(3)* %1222, align 4, !tbaa !5
  %1224 = fmul contract float %1221, %1223
  %1225 = fsub contract float %1220, %1224
  store float %1225, float addrspace(3)* %1189, align 4, !tbaa !5
  %1226 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 7), align 4, !tbaa !5
  %1227 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1228 = load float, float addrspace(3)* %1227, align 4, !tbaa !5
  %1229 = fmul contract float %1226, %1228
  %1230 = fsub contract float %1225, %1229
  store float %1230, float addrspace(3)* %1189, align 4, !tbaa !5
  %1231 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 8), align 16, !tbaa !5
  %1232 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1233 = load float, float addrspace(3)* %1232, align 4, !tbaa !5
  %1234 = fmul contract float %1231, %1233
  %1235 = fsub contract float %1230, %1234
  store float %1235, float addrspace(3)* %1189, align 4, !tbaa !5
  %1236 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 9), align 4, !tbaa !5
  %1237 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1238 = load float, float addrspace(3)* %1237, align 4, !tbaa !5
  %1239 = fmul contract float %1236, %1238
  %1240 = fsub contract float %1235, %1239
  store float %1240, float addrspace(3)* %1189, align 4, !tbaa !5
  %1241 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 10), align 8, !tbaa !5
  %1242 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1243 = load float, float addrspace(3)* %1242, align 4, !tbaa !5
  %1244 = fmul contract float %1241, %1243
  %1245 = fsub contract float %1240, %1244
  store float %1245, float addrspace(3)* %1189, align 4, !tbaa !5
  %1246 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 11), align 4, !tbaa !5
  %1247 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1248 = load float, float addrspace(3)* %1247, align 4, !tbaa !5
  %1249 = fmul contract float %1246, %1248
  %1250 = fsub contract float %1245, %1249
  store float %1250, float addrspace(3)* %1189, align 4, !tbaa !5
  %1251 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 12), align 16, !tbaa !5
  %1252 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1253 = load float, float addrspace(3)* %1252, align 4, !tbaa !5
  %1254 = fmul contract float %1251, %1253
  %1255 = fsub contract float %1250, %1254
  store float %1255, float addrspace(3)* %1189, align 4, !tbaa !5
  %1256 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1257 = load float, float addrspace(3)* %1256, align 4, !tbaa !5
  %1258 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 0), align 16, !tbaa !5
  %1259 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1260 = load float, float addrspace(3)* %1259, align 4, !tbaa !5
  %1261 = fmul contract float %1258, %1260
  %1262 = fsub contract float %1257, %1261
  store float %1262, float addrspace(3)* %1256, align 4, !tbaa !5
  %1263 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 1), align 4, !tbaa !5
  %1264 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1265 = load float, float addrspace(3)* %1264, align 4, !tbaa !5
  %1266 = fmul contract float %1263, %1265
  %1267 = fsub contract float %1262, %1266
  store float %1267, float addrspace(3)* %1256, align 4, !tbaa !5
  %1268 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 2), align 8, !tbaa !5
  %1269 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1270 = load float, float addrspace(3)* %1269, align 4, !tbaa !5
  %1271 = fmul contract float %1268, %1270
  %1272 = fsub contract float %1267, %1271
  store float %1272, float addrspace(3)* %1256, align 4, !tbaa !5
  %1273 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 3), align 4, !tbaa !5
  %1274 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1275 = load float, float addrspace(3)* %1274, align 4, !tbaa !5
  %1276 = fmul contract float %1273, %1275
  %1277 = fsub contract float %1272, %1276
  store float %1277, float addrspace(3)* %1256, align 4, !tbaa !5
  %1278 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 4), align 16, !tbaa !5
  %1279 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1280 = load float, float addrspace(3)* %1279, align 4, !tbaa !5
  %1281 = fmul contract float %1278, %1280
  %1282 = fsub contract float %1277, %1281
  store float %1282, float addrspace(3)* %1256, align 4, !tbaa !5
  %1283 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 5), align 4, !tbaa !5
  %1284 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1285 = load float, float addrspace(3)* %1284, align 4, !tbaa !5
  %1286 = fmul contract float %1283, %1285
  %1287 = fsub contract float %1282, %1286
  store float %1287, float addrspace(3)* %1256, align 4, !tbaa !5
  %1288 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 6), align 8, !tbaa !5
  %1289 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1290 = load float, float addrspace(3)* %1289, align 4, !tbaa !5
  %1291 = fmul contract float %1288, %1290
  %1292 = fsub contract float %1287, %1291
  store float %1292, float addrspace(3)* %1256, align 4, !tbaa !5
  %1293 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 7), align 4, !tbaa !5
  %1294 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1295 = load float, float addrspace(3)* %1294, align 4, !tbaa !5
  %1296 = fmul contract float %1293, %1295
  %1297 = fsub contract float %1292, %1296
  store float %1297, float addrspace(3)* %1256, align 4, !tbaa !5
  %1298 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 8), align 16, !tbaa !5
  %1299 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1300 = load float, float addrspace(3)* %1299, align 4, !tbaa !5
  %1301 = fmul contract float %1298, %1300
  %1302 = fsub contract float %1297, %1301
  store float %1302, float addrspace(3)* %1256, align 4, !tbaa !5
  %1303 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 9), align 4, !tbaa !5
  %1304 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1305 = load float, float addrspace(3)* %1304, align 4, !tbaa !5
  %1306 = fmul contract float %1303, %1305
  %1307 = fsub contract float %1302, %1306
  store float %1307, float addrspace(3)* %1256, align 4, !tbaa !5
  %1308 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 10), align 8, !tbaa !5
  %1309 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1310 = load float, float addrspace(3)* %1309, align 4, !tbaa !5
  %1311 = fmul contract float %1308, %1310
  %1312 = fsub contract float %1307, %1311
  store float %1312, float addrspace(3)* %1256, align 4, !tbaa !5
  %1313 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 11), align 4, !tbaa !5
  %1314 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1315 = load float, float addrspace(3)* %1314, align 4, !tbaa !5
  %1316 = fmul contract float %1313, %1315
  %1317 = fsub contract float %1312, %1316
  store float %1317, float addrspace(3)* %1256, align 4, !tbaa !5
  %1318 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 12), align 16, !tbaa !5
  %1319 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1320 = load float, float addrspace(3)* %1319, align 4, !tbaa !5
  %1321 = fmul contract float %1318, %1320
  %1322 = fsub contract float %1317, %1321
  store float %1322, float addrspace(3)* %1256, align 4, !tbaa !5
  %1323 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 13), align 4, !tbaa !5
  %1324 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1325 = load float, float addrspace(3)* %1324, align 4, !tbaa !5
  %1326 = fmul contract float %1323, %1325
  %1327 = fsub contract float %1322, %1326
  store float %1327, float addrspace(3)* %1256, align 4, !tbaa !5
  %1328 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1329 = load float, float addrspace(3)* %1328, align 4, !tbaa !5
  %1330 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 0), align 16, !tbaa !5
  %1331 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1332 = load float, float addrspace(3)* %1331, align 4, !tbaa !5
  %1333 = fmul contract float %1330, %1332
  %1334 = fsub contract float %1329, %1333
  store float %1334, float addrspace(3)* %1328, align 4, !tbaa !5
  %1335 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 1), align 4, !tbaa !5
  %1336 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1337 = load float, float addrspace(3)* %1336, align 4, !tbaa !5
  %1338 = fmul contract float %1335, %1337
  %1339 = fsub contract float %1334, %1338
  store float %1339, float addrspace(3)* %1328, align 4, !tbaa !5
  %1340 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 2), align 8, !tbaa !5
  %1341 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1342 = load float, float addrspace(3)* %1341, align 4, !tbaa !5
  %1343 = fmul contract float %1340, %1342
  %1344 = fsub contract float %1339, %1343
  store float %1344, float addrspace(3)* %1328, align 4, !tbaa !5
  %1345 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 3), align 4, !tbaa !5
  %1346 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1347 = load float, float addrspace(3)* %1346, align 4, !tbaa !5
  %1348 = fmul contract float %1345, %1347
  %1349 = fsub contract float %1344, %1348
  store float %1349, float addrspace(3)* %1328, align 4, !tbaa !5
  %1350 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 4), align 16, !tbaa !5
  %1351 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1352 = load float, float addrspace(3)* %1351, align 4, !tbaa !5
  %1353 = fmul contract float %1350, %1352
  %1354 = fsub contract float %1349, %1353
  store float %1354, float addrspace(3)* %1328, align 4, !tbaa !5
  %1355 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 5), align 4, !tbaa !5
  %1356 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1357 = load float, float addrspace(3)* %1356, align 4, !tbaa !5
  %1358 = fmul contract float %1355, %1357
  %1359 = fsub contract float %1354, %1358
  store float %1359, float addrspace(3)* %1328, align 4, !tbaa !5
  %1360 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 6), align 8, !tbaa !5
  %1361 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1362 = load float, float addrspace(3)* %1361, align 4, !tbaa !5
  %1363 = fmul contract float %1360, %1362
  %1364 = fsub contract float %1359, %1363
  store float %1364, float addrspace(3)* %1328, align 4, !tbaa !5
  %1365 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 7), align 4, !tbaa !5
  %1366 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1367 = load float, float addrspace(3)* %1366, align 4, !tbaa !5
  %1368 = fmul contract float %1365, %1367
  %1369 = fsub contract float %1364, %1368
  store float %1369, float addrspace(3)* %1328, align 4, !tbaa !5
  %1370 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 8), align 16, !tbaa !5
  %1371 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1372 = load float, float addrspace(3)* %1371, align 4, !tbaa !5
  %1373 = fmul contract float %1370, %1372
  %1374 = fsub contract float %1369, %1373
  store float %1374, float addrspace(3)* %1328, align 4, !tbaa !5
  %1375 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 9), align 4, !tbaa !5
  %1376 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1377 = load float, float addrspace(3)* %1376, align 4, !tbaa !5
  %1378 = fmul contract float %1375, %1377
  %1379 = fsub contract float %1374, %1378
  store float %1379, float addrspace(3)* %1328, align 4, !tbaa !5
  %1380 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 10), align 8, !tbaa !5
  %1381 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1382 = load float, float addrspace(3)* %1381, align 4, !tbaa !5
  %1383 = fmul contract float %1380, %1382
  %1384 = fsub contract float %1379, %1383
  store float %1384, float addrspace(3)* %1328, align 4, !tbaa !5
  %1385 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 11), align 4, !tbaa !5
  %1386 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1387 = load float, float addrspace(3)* %1386, align 4, !tbaa !5
  %1388 = fmul contract float %1385, %1387
  %1389 = fsub contract float %1384, %1388
  store float %1389, float addrspace(3)* %1328, align 4, !tbaa !5
  %1390 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 12), align 16, !tbaa !5
  %1391 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1392 = load float, float addrspace(3)* %1391, align 4, !tbaa !5
  %1393 = fmul contract float %1390, %1392
  %1394 = fsub contract float %1389, %1393
  store float %1394, float addrspace(3)* %1328, align 4, !tbaa !5
  %1395 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 13), align 4, !tbaa !5
  %1396 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1397 = load float, float addrspace(3)* %1396, align 4, !tbaa !5
  %1398 = fmul contract float %1395, %1397
  %1399 = fsub contract float %1394, %1398
  store float %1399, float addrspace(3)* %1328, align 4, !tbaa !5
  %1400 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 14), align 8, !tbaa !5
  %1401 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1402 = load float, float addrspace(3)* %1401, align 4, !tbaa !5
  %1403 = fmul contract float %1400, %1402
  %1404 = fsub contract float %1399, %1403
  store float %1404, float addrspace(3)* %1328, align 4, !tbaa !5
  %1405 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %1406 = load float, float addrspace(3)* %1405, align 4, !tbaa !5
  %1407 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 0), align 16, !tbaa !5
  %1408 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1409 = load float, float addrspace(3)* %1408, align 4, !tbaa !5
  %1410 = fmul contract float %1407, %1409
  %1411 = fsub contract float %1406, %1410
  store float %1411, float addrspace(3)* %1405, align 4, !tbaa !5
  %1412 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 1), align 4, !tbaa !5
  %1413 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1414 = load float, float addrspace(3)* %1413, align 4, !tbaa !5
  %1415 = fmul contract float %1412, %1414
  %1416 = fsub contract float %1411, %1415
  store float %1416, float addrspace(3)* %1405, align 4, !tbaa !5
  %1417 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 2), align 8, !tbaa !5
  %1418 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1419 = load float, float addrspace(3)* %1418, align 4, !tbaa !5
  %1420 = fmul contract float %1417, %1419
  %1421 = fsub contract float %1416, %1420
  store float %1421, float addrspace(3)* %1405, align 4, !tbaa !5
  %1422 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 3), align 4, !tbaa !5
  %1423 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1424 = load float, float addrspace(3)* %1423, align 4, !tbaa !5
  %1425 = fmul contract float %1422, %1424
  %1426 = fsub contract float %1421, %1425
  store float %1426, float addrspace(3)* %1405, align 4, !tbaa !5
  %1427 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 4), align 16, !tbaa !5
  %1428 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1429 = load float, float addrspace(3)* %1428, align 4, !tbaa !5
  %1430 = fmul contract float %1427, %1429
  %1431 = fsub contract float %1426, %1430
  store float %1431, float addrspace(3)* %1405, align 4, !tbaa !5
  %1432 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 5), align 4, !tbaa !5
  %1433 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1434 = load float, float addrspace(3)* %1433, align 4, !tbaa !5
  %1435 = fmul contract float %1432, %1434
  %1436 = fsub contract float %1431, %1435
  store float %1436, float addrspace(3)* %1405, align 4, !tbaa !5
  %1437 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 6), align 8, !tbaa !5
  %1438 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1439 = load float, float addrspace(3)* %1438, align 4, !tbaa !5
  %1440 = fmul contract float %1437, %1439
  %1441 = fsub contract float %1436, %1440
  store float %1441, float addrspace(3)* %1405, align 4, !tbaa !5
  %1442 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 7), align 4, !tbaa !5
  %1443 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1444 = load float, float addrspace(3)* %1443, align 4, !tbaa !5
  %1445 = fmul contract float %1442, %1444
  %1446 = fsub contract float %1441, %1445
  store float %1446, float addrspace(3)* %1405, align 4, !tbaa !5
  %1447 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 8), align 16, !tbaa !5
  %1448 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1449 = load float, float addrspace(3)* %1448, align 4, !tbaa !5
  %1450 = fmul contract float %1447, %1449
  %1451 = fsub contract float %1446, %1450
  store float %1451, float addrspace(3)* %1405, align 4, !tbaa !5
  %1452 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 9), align 4, !tbaa !5
  %1453 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1454 = load float, float addrspace(3)* %1453, align 4, !tbaa !5
  %1455 = fmul contract float %1452, %1454
  %1456 = fsub contract float %1451, %1455
  store float %1456, float addrspace(3)* %1405, align 4, !tbaa !5
  %1457 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 10), align 8, !tbaa !5
  %1458 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1459 = load float, float addrspace(3)* %1458, align 4, !tbaa !5
  %1460 = fmul contract float %1457, %1459
  %1461 = fsub contract float %1456, %1460
  store float %1461, float addrspace(3)* %1405, align 4, !tbaa !5
  %1462 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 11), align 4, !tbaa !5
  %1463 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1464 = load float, float addrspace(3)* %1463, align 4, !tbaa !5
  %1465 = fmul contract float %1462, %1464
  %1466 = fsub contract float %1461, %1465
  store float %1466, float addrspace(3)* %1405, align 4, !tbaa !5
  %1467 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 12), align 16, !tbaa !5
  %1468 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1469 = load float, float addrspace(3)* %1468, align 4, !tbaa !5
  %1470 = fmul contract float %1467, %1469
  %1471 = fsub contract float %1466, %1470
  store float %1471, float addrspace(3)* %1405, align 4, !tbaa !5
  %1472 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 13), align 4, !tbaa !5
  %1473 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1474 = load float, float addrspace(3)* %1473, align 4, !tbaa !5
  %1475 = fmul contract float %1472, %1474
  %1476 = fsub contract float %1471, %1475
  store float %1476, float addrspace(3)* %1405, align 4, !tbaa !5
  %1477 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 14), align 8, !tbaa !5
  %1478 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1479 = load float, float addrspace(3)* %1478, align 4, !tbaa !5
  %1480 = fmul contract float %1477, %1479
  %1481 = fsub contract float %1476, %1480
  store float %1481, float addrspace(3)* %1405, align 4, !tbaa !5
  %1482 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 15), align 4, !tbaa !5
  %1483 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1484 = load float, float addrspace(3)* %1483, align 4, !tbaa !5
  %1485 = fmul contract float %1482, %1484
  %1486 = fsub contract float %1481, %1485
  store float %1486, float addrspace(3)* %1405, align 4, !tbaa !5
  %1487 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %1488 = load float, float addrspace(3)* %1487, align 4, !tbaa !5
  %1489 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 0), align 16, !tbaa !5
  %1490 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1491 = load float, float addrspace(3)* %1490, align 4, !tbaa !5
  %1492 = fmul contract float %1489, %1491
  %1493 = fsub contract float %1488, %1492
  store float %1493, float addrspace(3)* %1487, align 4, !tbaa !5
  %1494 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 1), align 4, !tbaa !5
  %1495 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1496 = load float, float addrspace(3)* %1495, align 4, !tbaa !5
  %1497 = fmul contract float %1494, %1496
  %1498 = fsub contract float %1493, %1497
  store float %1498, float addrspace(3)* %1487, align 4, !tbaa !5
  %1499 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 2), align 8, !tbaa !5
  %1500 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1501 = load float, float addrspace(3)* %1500, align 4, !tbaa !5
  %1502 = fmul contract float %1499, %1501
  %1503 = fsub contract float %1498, %1502
  store float %1503, float addrspace(3)* %1487, align 4, !tbaa !5
  %1504 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 3), align 4, !tbaa !5
  %1505 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1506 = load float, float addrspace(3)* %1505, align 4, !tbaa !5
  %1507 = fmul contract float %1504, %1506
  %1508 = fsub contract float %1503, %1507
  store float %1508, float addrspace(3)* %1487, align 4, !tbaa !5
  %1509 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 4), align 16, !tbaa !5
  %1510 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1511 = load float, float addrspace(3)* %1510, align 4, !tbaa !5
  %1512 = fmul contract float %1509, %1511
  %1513 = fsub contract float %1508, %1512
  store float %1513, float addrspace(3)* %1487, align 4, !tbaa !5
  %1514 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 5), align 4, !tbaa !5
  %1515 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1516 = load float, float addrspace(3)* %1515, align 4, !tbaa !5
  %1517 = fmul contract float %1514, %1516
  %1518 = fsub contract float %1513, %1517
  store float %1518, float addrspace(3)* %1487, align 4, !tbaa !5
  %1519 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 6), align 8, !tbaa !5
  %1520 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1521 = load float, float addrspace(3)* %1520, align 4, !tbaa !5
  %1522 = fmul contract float %1519, %1521
  %1523 = fsub contract float %1518, %1522
  store float %1523, float addrspace(3)* %1487, align 4, !tbaa !5
  %1524 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 7), align 4, !tbaa !5
  %1525 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1526 = load float, float addrspace(3)* %1525, align 4, !tbaa !5
  %1527 = fmul contract float %1524, %1526
  %1528 = fsub contract float %1523, %1527
  store float %1528, float addrspace(3)* %1487, align 4, !tbaa !5
  %1529 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 8), align 16, !tbaa !5
  %1530 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1531 = load float, float addrspace(3)* %1530, align 4, !tbaa !5
  %1532 = fmul contract float %1529, %1531
  %1533 = fsub contract float %1528, %1532
  store float %1533, float addrspace(3)* %1487, align 4, !tbaa !5
  %1534 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 9), align 4, !tbaa !5
  %1535 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1536 = load float, float addrspace(3)* %1535, align 4, !tbaa !5
  %1537 = fmul contract float %1534, %1536
  %1538 = fsub contract float %1533, %1537
  store float %1538, float addrspace(3)* %1487, align 4, !tbaa !5
  %1539 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 10), align 8, !tbaa !5
  %1540 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1541 = load float, float addrspace(3)* %1540, align 4, !tbaa !5
  %1542 = fmul contract float %1539, %1541
  %1543 = fsub contract float %1538, %1542
  store float %1543, float addrspace(3)* %1487, align 4, !tbaa !5
  %1544 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 11), align 4, !tbaa !5
  %1545 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1546 = load float, float addrspace(3)* %1545, align 4, !tbaa !5
  %1547 = fmul contract float %1544, %1546
  %1548 = fsub contract float %1543, %1547
  store float %1548, float addrspace(3)* %1487, align 4, !tbaa !5
  %1549 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 12), align 16, !tbaa !5
  %1550 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1551 = load float, float addrspace(3)* %1550, align 4, !tbaa !5
  %1552 = fmul contract float %1549, %1551
  %1553 = fsub contract float %1548, %1552
  store float %1553, float addrspace(3)* %1487, align 4, !tbaa !5
  %1554 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 13), align 4, !tbaa !5
  %1555 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1556 = load float, float addrspace(3)* %1555, align 4, !tbaa !5
  %1557 = fmul contract float %1554, %1556
  %1558 = fsub contract float %1553, %1557
  store float %1558, float addrspace(3)* %1487, align 4, !tbaa !5
  %1559 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 14), align 8, !tbaa !5
  %1560 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1561 = load float, float addrspace(3)* %1560, align 4, !tbaa !5
  %1562 = fmul contract float %1559, %1561
  %1563 = fsub contract float %1558, %1562
  store float %1563, float addrspace(3)* %1487, align 4, !tbaa !5
  %1564 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 15), align 4, !tbaa !5
  %1565 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1566 = load float, float addrspace(3)* %1565, align 4, !tbaa !5
  %1567 = fmul contract float %1564, %1566
  %1568 = fsub contract float %1563, %1567
  store float %1568, float addrspace(3)* %1487, align 4, !tbaa !5
  %1569 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 16), align 16, !tbaa !5
  %1570 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %1571 = load float, float addrspace(3)* %1570, align 4, !tbaa !5
  %1572 = fmul contract float %1569, %1571
  %1573 = fsub contract float %1568, %1572
  store float %1573, float addrspace(3)* %1487, align 4, !tbaa !5
  %1574 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %1575 = load float, float addrspace(3)* %1574, align 4, !tbaa !5
  %1576 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 0), align 16, !tbaa !5
  %1577 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1578 = load float, float addrspace(3)* %1577, align 4, !tbaa !5
  %1579 = fmul contract float %1576, %1578
  %1580 = fsub contract float %1575, %1579
  store float %1580, float addrspace(3)* %1574, align 4, !tbaa !5
  %1581 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 1), align 4, !tbaa !5
  %1582 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1583 = load float, float addrspace(3)* %1582, align 4, !tbaa !5
  %1584 = fmul contract float %1581, %1583
  %1585 = fsub contract float %1580, %1584
  store float %1585, float addrspace(3)* %1574, align 4, !tbaa !5
  %1586 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 2), align 8, !tbaa !5
  %1587 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1588 = load float, float addrspace(3)* %1587, align 4, !tbaa !5
  %1589 = fmul contract float %1586, %1588
  %1590 = fsub contract float %1585, %1589
  store float %1590, float addrspace(3)* %1574, align 4, !tbaa !5
  %1591 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 3), align 4, !tbaa !5
  %1592 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1593 = load float, float addrspace(3)* %1592, align 4, !tbaa !5
  %1594 = fmul contract float %1591, %1593
  %1595 = fsub contract float %1590, %1594
  store float %1595, float addrspace(3)* %1574, align 4, !tbaa !5
  %1596 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 4), align 16, !tbaa !5
  %1597 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1598 = load float, float addrspace(3)* %1597, align 4, !tbaa !5
  %1599 = fmul contract float %1596, %1598
  %1600 = fsub contract float %1595, %1599
  store float %1600, float addrspace(3)* %1574, align 4, !tbaa !5
  %1601 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 5), align 4, !tbaa !5
  %1602 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1603 = load float, float addrspace(3)* %1602, align 4, !tbaa !5
  %1604 = fmul contract float %1601, %1603
  %1605 = fsub contract float %1600, %1604
  store float %1605, float addrspace(3)* %1574, align 4, !tbaa !5
  %1606 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 6), align 8, !tbaa !5
  %1607 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1608 = load float, float addrspace(3)* %1607, align 4, !tbaa !5
  %1609 = fmul contract float %1606, %1608
  %1610 = fsub contract float %1605, %1609
  store float %1610, float addrspace(3)* %1574, align 4, !tbaa !5
  %1611 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 7), align 4, !tbaa !5
  %1612 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1613 = load float, float addrspace(3)* %1612, align 4, !tbaa !5
  %1614 = fmul contract float %1611, %1613
  %1615 = fsub contract float %1610, %1614
  store float %1615, float addrspace(3)* %1574, align 4, !tbaa !5
  %1616 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 8), align 16, !tbaa !5
  %1617 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1618 = load float, float addrspace(3)* %1617, align 4, !tbaa !5
  %1619 = fmul contract float %1616, %1618
  %1620 = fsub contract float %1615, %1619
  store float %1620, float addrspace(3)* %1574, align 4, !tbaa !5
  %1621 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 9), align 4, !tbaa !5
  %1622 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1623 = load float, float addrspace(3)* %1622, align 4, !tbaa !5
  %1624 = fmul contract float %1621, %1623
  %1625 = fsub contract float %1620, %1624
  store float %1625, float addrspace(3)* %1574, align 4, !tbaa !5
  %1626 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 10), align 8, !tbaa !5
  %1627 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1628 = load float, float addrspace(3)* %1627, align 4, !tbaa !5
  %1629 = fmul contract float %1626, %1628
  %1630 = fsub contract float %1625, %1629
  store float %1630, float addrspace(3)* %1574, align 4, !tbaa !5
  %1631 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 11), align 4, !tbaa !5
  %1632 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1633 = load float, float addrspace(3)* %1632, align 4, !tbaa !5
  %1634 = fmul contract float %1631, %1633
  %1635 = fsub contract float %1630, %1634
  store float %1635, float addrspace(3)* %1574, align 4, !tbaa !5
  %1636 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 12), align 16, !tbaa !5
  %1637 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1638 = load float, float addrspace(3)* %1637, align 4, !tbaa !5
  %1639 = fmul contract float %1636, %1638
  %1640 = fsub contract float %1635, %1639
  store float %1640, float addrspace(3)* %1574, align 4, !tbaa !5
  %1641 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 13), align 4, !tbaa !5
  %1642 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1643 = load float, float addrspace(3)* %1642, align 4, !tbaa !5
  %1644 = fmul contract float %1641, %1643
  %1645 = fsub contract float %1640, %1644
  store float %1645, float addrspace(3)* %1574, align 4, !tbaa !5
  %1646 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 14), align 8, !tbaa !5
  %1647 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1648 = load float, float addrspace(3)* %1647, align 4, !tbaa !5
  %1649 = fmul contract float %1646, %1648
  %1650 = fsub contract float %1645, %1649
  store float %1650, float addrspace(3)* %1574, align 4, !tbaa !5
  %1651 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 15), align 4, !tbaa !5
  %1652 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1653 = load float, float addrspace(3)* %1652, align 4, !tbaa !5
  %1654 = fmul contract float %1651, %1653
  %1655 = fsub contract float %1650, %1654
  store float %1655, float addrspace(3)* %1574, align 4, !tbaa !5
  %1656 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 16), align 16, !tbaa !5
  %1657 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %1658 = load float, float addrspace(3)* %1657, align 4, !tbaa !5
  %1659 = fmul contract float %1656, %1658
  %1660 = fsub contract float %1655, %1659
  store float %1660, float addrspace(3)* %1574, align 4, !tbaa !5
  %1661 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 17), align 4, !tbaa !5
  %1662 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %1663 = load float, float addrspace(3)* %1662, align 4, !tbaa !5
  %1664 = fmul contract float %1661, %1663
  %1665 = fsub contract float %1660, %1664
  store float %1665, float addrspace(3)* %1574, align 4, !tbaa !5
  %1666 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %1667 = load float, float addrspace(3)* %1666, align 4, !tbaa !5
  %1668 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 0), align 16, !tbaa !5
  %1669 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1670 = load float, float addrspace(3)* %1669, align 4, !tbaa !5
  %1671 = fmul contract float %1668, %1670
  %1672 = fsub contract float %1667, %1671
  store float %1672, float addrspace(3)* %1666, align 4, !tbaa !5
  %1673 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 1), align 4, !tbaa !5
  %1674 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1675 = load float, float addrspace(3)* %1674, align 4, !tbaa !5
  %1676 = fmul contract float %1673, %1675
  %1677 = fsub contract float %1672, %1676
  store float %1677, float addrspace(3)* %1666, align 4, !tbaa !5
  %1678 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 2), align 8, !tbaa !5
  %1679 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1680 = load float, float addrspace(3)* %1679, align 4, !tbaa !5
  %1681 = fmul contract float %1678, %1680
  %1682 = fsub contract float %1677, %1681
  store float %1682, float addrspace(3)* %1666, align 4, !tbaa !5
  %1683 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 3), align 4, !tbaa !5
  %1684 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1685 = load float, float addrspace(3)* %1684, align 4, !tbaa !5
  %1686 = fmul contract float %1683, %1685
  %1687 = fsub contract float %1682, %1686
  store float %1687, float addrspace(3)* %1666, align 4, !tbaa !5
  %1688 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 4), align 16, !tbaa !5
  %1689 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1690 = load float, float addrspace(3)* %1689, align 4, !tbaa !5
  %1691 = fmul contract float %1688, %1690
  %1692 = fsub contract float %1687, %1691
  store float %1692, float addrspace(3)* %1666, align 4, !tbaa !5
  %1693 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 5), align 4, !tbaa !5
  %1694 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1695 = load float, float addrspace(3)* %1694, align 4, !tbaa !5
  %1696 = fmul contract float %1693, %1695
  %1697 = fsub contract float %1692, %1696
  store float %1697, float addrspace(3)* %1666, align 4, !tbaa !5
  %1698 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 6), align 8, !tbaa !5
  %1699 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1700 = load float, float addrspace(3)* %1699, align 4, !tbaa !5
  %1701 = fmul contract float %1698, %1700
  %1702 = fsub contract float %1697, %1701
  store float %1702, float addrspace(3)* %1666, align 4, !tbaa !5
  %1703 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 7), align 4, !tbaa !5
  %1704 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1705 = load float, float addrspace(3)* %1704, align 4, !tbaa !5
  %1706 = fmul contract float %1703, %1705
  %1707 = fsub contract float %1702, %1706
  store float %1707, float addrspace(3)* %1666, align 4, !tbaa !5
  %1708 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 8), align 16, !tbaa !5
  %1709 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1710 = load float, float addrspace(3)* %1709, align 4, !tbaa !5
  %1711 = fmul contract float %1708, %1710
  %1712 = fsub contract float %1707, %1711
  store float %1712, float addrspace(3)* %1666, align 4, !tbaa !5
  %1713 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 9), align 4, !tbaa !5
  %1714 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1715 = load float, float addrspace(3)* %1714, align 4, !tbaa !5
  %1716 = fmul contract float %1713, %1715
  %1717 = fsub contract float %1712, %1716
  store float %1717, float addrspace(3)* %1666, align 4, !tbaa !5
  %1718 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 10), align 8, !tbaa !5
  %1719 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1720 = load float, float addrspace(3)* %1719, align 4, !tbaa !5
  %1721 = fmul contract float %1718, %1720
  %1722 = fsub contract float %1717, %1721
  store float %1722, float addrspace(3)* %1666, align 4, !tbaa !5
  %1723 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 11), align 4, !tbaa !5
  %1724 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1725 = load float, float addrspace(3)* %1724, align 4, !tbaa !5
  %1726 = fmul contract float %1723, %1725
  %1727 = fsub contract float %1722, %1726
  store float %1727, float addrspace(3)* %1666, align 4, !tbaa !5
  %1728 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 12), align 16, !tbaa !5
  %1729 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1730 = load float, float addrspace(3)* %1729, align 4, !tbaa !5
  %1731 = fmul contract float %1728, %1730
  %1732 = fsub contract float %1727, %1731
  store float %1732, float addrspace(3)* %1666, align 4, !tbaa !5
  %1733 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 13), align 4, !tbaa !5
  %1734 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1735 = load float, float addrspace(3)* %1734, align 4, !tbaa !5
  %1736 = fmul contract float %1733, %1735
  %1737 = fsub contract float %1732, %1736
  store float %1737, float addrspace(3)* %1666, align 4, !tbaa !5
  %1738 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 14), align 8, !tbaa !5
  %1739 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1740 = load float, float addrspace(3)* %1739, align 4, !tbaa !5
  %1741 = fmul contract float %1738, %1740
  %1742 = fsub contract float %1737, %1741
  store float %1742, float addrspace(3)* %1666, align 4, !tbaa !5
  %1743 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 15), align 4, !tbaa !5
  %1744 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1745 = load float, float addrspace(3)* %1744, align 4, !tbaa !5
  %1746 = fmul contract float %1743, %1745
  %1747 = fsub contract float %1742, %1746
  store float %1747, float addrspace(3)* %1666, align 4, !tbaa !5
  %1748 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 16), align 16, !tbaa !5
  %1749 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %1750 = load float, float addrspace(3)* %1749, align 4, !tbaa !5
  %1751 = fmul contract float %1748, %1750
  %1752 = fsub contract float %1747, %1751
  store float %1752, float addrspace(3)* %1666, align 4, !tbaa !5
  %1753 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 17), align 4, !tbaa !5
  %1754 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %1755 = load float, float addrspace(3)* %1754, align 4, !tbaa !5
  %1756 = fmul contract float %1753, %1755
  %1757 = fsub contract float %1752, %1756
  store float %1757, float addrspace(3)* %1666, align 4, !tbaa !5
  %1758 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 18), align 8, !tbaa !5
  %1759 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %1760 = load float, float addrspace(3)* %1759, align 4, !tbaa !5
  %1761 = fmul contract float %1758, %1760
  %1762 = fsub contract float %1757, %1761
  store float %1762, float addrspace(3)* %1666, align 4, !tbaa !5
  %1763 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %1764 = load float, float addrspace(3)* %1763, align 4, !tbaa !5
  %1765 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 0), align 16, !tbaa !5
  %1766 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1767 = load float, float addrspace(3)* %1766, align 4, !tbaa !5
  %1768 = fmul contract float %1765, %1767
  %1769 = fsub contract float %1764, %1768
  store float %1769, float addrspace(3)* %1763, align 4, !tbaa !5
  %1770 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 1), align 4, !tbaa !5
  %1771 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1772 = load float, float addrspace(3)* %1771, align 4, !tbaa !5
  %1773 = fmul contract float %1770, %1772
  %1774 = fsub contract float %1769, %1773
  store float %1774, float addrspace(3)* %1763, align 4, !tbaa !5
  %1775 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 2), align 8, !tbaa !5
  %1776 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1777 = load float, float addrspace(3)* %1776, align 4, !tbaa !5
  %1778 = fmul contract float %1775, %1777
  %1779 = fsub contract float %1774, %1778
  store float %1779, float addrspace(3)* %1763, align 4, !tbaa !5
  %1780 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 3), align 4, !tbaa !5
  %1781 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1782 = load float, float addrspace(3)* %1781, align 4, !tbaa !5
  %1783 = fmul contract float %1780, %1782
  %1784 = fsub contract float %1779, %1783
  store float %1784, float addrspace(3)* %1763, align 4, !tbaa !5
  %1785 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 4), align 16, !tbaa !5
  %1786 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1787 = load float, float addrspace(3)* %1786, align 4, !tbaa !5
  %1788 = fmul contract float %1785, %1787
  %1789 = fsub contract float %1784, %1788
  store float %1789, float addrspace(3)* %1763, align 4, !tbaa !5
  %1790 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 5), align 4, !tbaa !5
  %1791 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1792 = load float, float addrspace(3)* %1791, align 4, !tbaa !5
  %1793 = fmul contract float %1790, %1792
  %1794 = fsub contract float %1789, %1793
  store float %1794, float addrspace(3)* %1763, align 4, !tbaa !5
  %1795 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 6), align 8, !tbaa !5
  %1796 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1797 = load float, float addrspace(3)* %1796, align 4, !tbaa !5
  %1798 = fmul contract float %1795, %1797
  %1799 = fsub contract float %1794, %1798
  store float %1799, float addrspace(3)* %1763, align 4, !tbaa !5
  %1800 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 7), align 4, !tbaa !5
  %1801 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1802 = load float, float addrspace(3)* %1801, align 4, !tbaa !5
  %1803 = fmul contract float %1800, %1802
  %1804 = fsub contract float %1799, %1803
  store float %1804, float addrspace(3)* %1763, align 4, !tbaa !5
  %1805 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 8), align 16, !tbaa !5
  %1806 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1807 = load float, float addrspace(3)* %1806, align 4, !tbaa !5
  %1808 = fmul contract float %1805, %1807
  %1809 = fsub contract float %1804, %1808
  store float %1809, float addrspace(3)* %1763, align 4, !tbaa !5
  %1810 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 9), align 4, !tbaa !5
  %1811 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1812 = load float, float addrspace(3)* %1811, align 4, !tbaa !5
  %1813 = fmul contract float %1810, %1812
  %1814 = fsub contract float %1809, %1813
  store float %1814, float addrspace(3)* %1763, align 4, !tbaa !5
  %1815 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 10), align 8, !tbaa !5
  %1816 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1817 = load float, float addrspace(3)* %1816, align 4, !tbaa !5
  %1818 = fmul contract float %1815, %1817
  %1819 = fsub contract float %1814, %1818
  store float %1819, float addrspace(3)* %1763, align 4, !tbaa !5
  %1820 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 11), align 4, !tbaa !5
  %1821 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1822 = load float, float addrspace(3)* %1821, align 4, !tbaa !5
  %1823 = fmul contract float %1820, %1822
  %1824 = fsub contract float %1819, %1823
  store float %1824, float addrspace(3)* %1763, align 4, !tbaa !5
  %1825 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 12), align 16, !tbaa !5
  %1826 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1827 = load float, float addrspace(3)* %1826, align 4, !tbaa !5
  %1828 = fmul contract float %1825, %1827
  %1829 = fsub contract float %1824, %1828
  store float %1829, float addrspace(3)* %1763, align 4, !tbaa !5
  %1830 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 13), align 4, !tbaa !5
  %1831 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1832 = load float, float addrspace(3)* %1831, align 4, !tbaa !5
  %1833 = fmul contract float %1830, %1832
  %1834 = fsub contract float %1829, %1833
  store float %1834, float addrspace(3)* %1763, align 4, !tbaa !5
  %1835 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 14), align 8, !tbaa !5
  %1836 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1837 = load float, float addrspace(3)* %1836, align 4, !tbaa !5
  %1838 = fmul contract float %1835, %1837
  %1839 = fsub contract float %1834, %1838
  store float %1839, float addrspace(3)* %1763, align 4, !tbaa !5
  %1840 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 15), align 4, !tbaa !5
  %1841 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1842 = load float, float addrspace(3)* %1841, align 4, !tbaa !5
  %1843 = fmul contract float %1840, %1842
  %1844 = fsub contract float %1839, %1843
  store float %1844, float addrspace(3)* %1763, align 4, !tbaa !5
  %1845 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 16), align 16, !tbaa !5
  %1846 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %1847 = load float, float addrspace(3)* %1846, align 4, !tbaa !5
  %1848 = fmul contract float %1845, %1847
  %1849 = fsub contract float %1844, %1848
  store float %1849, float addrspace(3)* %1763, align 4, !tbaa !5
  %1850 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 17), align 4, !tbaa !5
  %1851 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %1852 = load float, float addrspace(3)* %1851, align 4, !tbaa !5
  %1853 = fmul contract float %1850, %1852
  %1854 = fsub contract float %1849, %1853
  store float %1854, float addrspace(3)* %1763, align 4, !tbaa !5
  %1855 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 18), align 8, !tbaa !5
  %1856 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %1857 = load float, float addrspace(3)* %1856, align 4, !tbaa !5
  %1858 = fmul contract float %1855, %1857
  %1859 = fsub contract float %1854, %1858
  store float %1859, float addrspace(3)* %1763, align 4, !tbaa !5
  %1860 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 19), align 4, !tbaa !5
  %1861 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %1862 = load float, float addrspace(3)* %1861, align 4, !tbaa !5
  %1863 = fmul contract float %1860, %1862
  %1864 = fsub contract float %1859, %1863
  store float %1864, float addrspace(3)* %1763, align 4, !tbaa !5
  %1865 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %1866 = load float, float addrspace(3)* %1865, align 4, !tbaa !5
  %1867 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 0), align 16, !tbaa !5
  %1868 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1869 = load float, float addrspace(3)* %1868, align 4, !tbaa !5
  %1870 = fmul contract float %1867, %1869
  %1871 = fsub contract float %1866, %1870
  store float %1871, float addrspace(3)* %1865, align 4, !tbaa !5
  %1872 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 1), align 4, !tbaa !5
  %1873 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1874 = load float, float addrspace(3)* %1873, align 4, !tbaa !5
  %1875 = fmul contract float %1872, %1874
  %1876 = fsub contract float %1871, %1875
  store float %1876, float addrspace(3)* %1865, align 4, !tbaa !5
  %1877 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 2), align 8, !tbaa !5
  %1878 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1879 = load float, float addrspace(3)* %1878, align 4, !tbaa !5
  %1880 = fmul contract float %1877, %1879
  %1881 = fsub contract float %1876, %1880
  store float %1881, float addrspace(3)* %1865, align 4, !tbaa !5
  %1882 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 3), align 4, !tbaa !5
  %1883 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1884 = load float, float addrspace(3)* %1883, align 4, !tbaa !5
  %1885 = fmul contract float %1882, %1884
  %1886 = fsub contract float %1881, %1885
  store float %1886, float addrspace(3)* %1865, align 4, !tbaa !5
  %1887 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 4), align 16, !tbaa !5
  %1888 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1889 = load float, float addrspace(3)* %1888, align 4, !tbaa !5
  %1890 = fmul contract float %1887, %1889
  %1891 = fsub contract float %1886, %1890
  store float %1891, float addrspace(3)* %1865, align 4, !tbaa !5
  %1892 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 5), align 4, !tbaa !5
  %1893 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %1894 = load float, float addrspace(3)* %1893, align 4, !tbaa !5
  %1895 = fmul contract float %1892, %1894
  %1896 = fsub contract float %1891, %1895
  store float %1896, float addrspace(3)* %1865, align 4, !tbaa !5
  %1897 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 6), align 8, !tbaa !5
  %1898 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %1899 = load float, float addrspace(3)* %1898, align 4, !tbaa !5
  %1900 = fmul contract float %1897, %1899
  %1901 = fsub contract float %1896, %1900
  store float %1901, float addrspace(3)* %1865, align 4, !tbaa !5
  %1902 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 7), align 4, !tbaa !5
  %1903 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %1904 = load float, float addrspace(3)* %1903, align 4, !tbaa !5
  %1905 = fmul contract float %1902, %1904
  %1906 = fsub contract float %1901, %1905
  store float %1906, float addrspace(3)* %1865, align 4, !tbaa !5
  %1907 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 8), align 16, !tbaa !5
  %1908 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %1909 = load float, float addrspace(3)* %1908, align 4, !tbaa !5
  %1910 = fmul contract float %1907, %1909
  %1911 = fsub contract float %1906, %1910
  store float %1911, float addrspace(3)* %1865, align 4, !tbaa !5
  %1912 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 9), align 4, !tbaa !5
  %1913 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %1914 = load float, float addrspace(3)* %1913, align 4, !tbaa !5
  %1915 = fmul contract float %1912, %1914
  %1916 = fsub contract float %1911, %1915
  store float %1916, float addrspace(3)* %1865, align 4, !tbaa !5
  %1917 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 10), align 8, !tbaa !5
  %1918 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %1919 = load float, float addrspace(3)* %1918, align 4, !tbaa !5
  %1920 = fmul contract float %1917, %1919
  %1921 = fsub contract float %1916, %1920
  store float %1921, float addrspace(3)* %1865, align 4, !tbaa !5
  %1922 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 11), align 4, !tbaa !5
  %1923 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %1924 = load float, float addrspace(3)* %1923, align 4, !tbaa !5
  %1925 = fmul contract float %1922, %1924
  %1926 = fsub contract float %1921, %1925
  store float %1926, float addrspace(3)* %1865, align 4, !tbaa !5
  %1927 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 12), align 16, !tbaa !5
  %1928 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %1929 = load float, float addrspace(3)* %1928, align 4, !tbaa !5
  %1930 = fmul contract float %1927, %1929
  %1931 = fsub contract float %1926, %1930
  store float %1931, float addrspace(3)* %1865, align 4, !tbaa !5
  %1932 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 13), align 4, !tbaa !5
  %1933 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %1934 = load float, float addrspace(3)* %1933, align 4, !tbaa !5
  %1935 = fmul contract float %1932, %1934
  %1936 = fsub contract float %1931, %1935
  store float %1936, float addrspace(3)* %1865, align 4, !tbaa !5
  %1937 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 14), align 8, !tbaa !5
  %1938 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %1939 = load float, float addrspace(3)* %1938, align 4, !tbaa !5
  %1940 = fmul contract float %1937, %1939
  %1941 = fsub contract float %1936, %1940
  store float %1941, float addrspace(3)* %1865, align 4, !tbaa !5
  %1942 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 15), align 4, !tbaa !5
  %1943 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %1944 = load float, float addrspace(3)* %1943, align 4, !tbaa !5
  %1945 = fmul contract float %1942, %1944
  %1946 = fsub contract float %1941, %1945
  store float %1946, float addrspace(3)* %1865, align 4, !tbaa !5
  %1947 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 16), align 16, !tbaa !5
  %1948 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %1949 = load float, float addrspace(3)* %1948, align 4, !tbaa !5
  %1950 = fmul contract float %1947, %1949
  %1951 = fsub contract float %1946, %1950
  store float %1951, float addrspace(3)* %1865, align 4, !tbaa !5
  %1952 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 17), align 4, !tbaa !5
  %1953 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %1954 = load float, float addrspace(3)* %1953, align 4, !tbaa !5
  %1955 = fmul contract float %1952, %1954
  %1956 = fsub contract float %1951, %1955
  store float %1956, float addrspace(3)* %1865, align 4, !tbaa !5
  %1957 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 18), align 8, !tbaa !5
  %1958 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %1959 = load float, float addrspace(3)* %1958, align 4, !tbaa !5
  %1960 = fmul contract float %1957, %1959
  %1961 = fsub contract float %1956, %1960
  store float %1961, float addrspace(3)* %1865, align 4, !tbaa !5
  %1962 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 19), align 4, !tbaa !5
  %1963 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %1964 = load float, float addrspace(3)* %1963, align 4, !tbaa !5
  %1965 = fmul contract float %1962, %1964
  %1966 = fsub contract float %1961, %1965
  store float %1966, float addrspace(3)* %1865, align 4, !tbaa !5
  %1967 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 20), align 16, !tbaa !5
  %1968 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %1969 = load float, float addrspace(3)* %1968, align 4, !tbaa !5
  %1970 = fmul contract float %1967, %1969
  %1971 = fsub contract float %1966, %1970
  store float %1971, float addrspace(3)* %1865, align 4, !tbaa !5
  %1972 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %1973 = load float, float addrspace(3)* %1972, align 4, !tbaa !5
  %1974 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 0), align 16, !tbaa !5
  %1975 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %1976 = load float, float addrspace(3)* %1975, align 4, !tbaa !5
  %1977 = fmul contract float %1974, %1976
  %1978 = fsub contract float %1973, %1977
  store float %1978, float addrspace(3)* %1972, align 4, !tbaa !5
  %1979 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 1), align 4, !tbaa !5
  %1980 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %1981 = load float, float addrspace(3)* %1980, align 4, !tbaa !5
  %1982 = fmul contract float %1979, %1981
  %1983 = fsub contract float %1978, %1982
  store float %1983, float addrspace(3)* %1972, align 4, !tbaa !5
  %1984 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 2), align 8, !tbaa !5
  %1985 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %1986 = load float, float addrspace(3)* %1985, align 4, !tbaa !5
  %1987 = fmul contract float %1984, %1986
  %1988 = fsub contract float %1983, %1987
  store float %1988, float addrspace(3)* %1972, align 4, !tbaa !5
  %1989 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 3), align 4, !tbaa !5
  %1990 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %1991 = load float, float addrspace(3)* %1990, align 4, !tbaa !5
  %1992 = fmul contract float %1989, %1991
  %1993 = fsub contract float %1988, %1992
  store float %1993, float addrspace(3)* %1972, align 4, !tbaa !5
  %1994 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 4), align 16, !tbaa !5
  %1995 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %1996 = load float, float addrspace(3)* %1995, align 4, !tbaa !5
  %1997 = fmul contract float %1994, %1996
  %1998 = fsub contract float %1993, %1997
  store float %1998, float addrspace(3)* %1972, align 4, !tbaa !5
  %1999 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 5), align 4, !tbaa !5
  %2000 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2001 = load float, float addrspace(3)* %2000, align 4, !tbaa !5
  %2002 = fmul contract float %1999, %2001
  %2003 = fsub contract float %1998, %2002
  store float %2003, float addrspace(3)* %1972, align 4, !tbaa !5
  %2004 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 6), align 8, !tbaa !5
  %2005 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2006 = load float, float addrspace(3)* %2005, align 4, !tbaa !5
  %2007 = fmul contract float %2004, %2006
  %2008 = fsub contract float %2003, %2007
  store float %2008, float addrspace(3)* %1972, align 4, !tbaa !5
  %2009 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 7), align 4, !tbaa !5
  %2010 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2011 = load float, float addrspace(3)* %2010, align 4, !tbaa !5
  %2012 = fmul contract float %2009, %2011
  %2013 = fsub contract float %2008, %2012
  store float %2013, float addrspace(3)* %1972, align 4, !tbaa !5
  %2014 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 8), align 16, !tbaa !5
  %2015 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2016 = load float, float addrspace(3)* %2015, align 4, !tbaa !5
  %2017 = fmul contract float %2014, %2016
  %2018 = fsub contract float %2013, %2017
  store float %2018, float addrspace(3)* %1972, align 4, !tbaa !5
  %2019 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 9), align 4, !tbaa !5
  %2020 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2021 = load float, float addrspace(3)* %2020, align 4, !tbaa !5
  %2022 = fmul contract float %2019, %2021
  %2023 = fsub contract float %2018, %2022
  store float %2023, float addrspace(3)* %1972, align 4, !tbaa !5
  %2024 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 10), align 8, !tbaa !5
  %2025 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2026 = load float, float addrspace(3)* %2025, align 4, !tbaa !5
  %2027 = fmul contract float %2024, %2026
  %2028 = fsub contract float %2023, %2027
  store float %2028, float addrspace(3)* %1972, align 4, !tbaa !5
  %2029 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 11), align 4, !tbaa !5
  %2030 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2031 = load float, float addrspace(3)* %2030, align 4, !tbaa !5
  %2032 = fmul contract float %2029, %2031
  %2033 = fsub contract float %2028, %2032
  store float %2033, float addrspace(3)* %1972, align 4, !tbaa !5
  %2034 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 12), align 16, !tbaa !5
  %2035 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2036 = load float, float addrspace(3)* %2035, align 4, !tbaa !5
  %2037 = fmul contract float %2034, %2036
  %2038 = fsub contract float %2033, %2037
  store float %2038, float addrspace(3)* %1972, align 4, !tbaa !5
  %2039 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 13), align 4, !tbaa !5
  %2040 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2041 = load float, float addrspace(3)* %2040, align 4, !tbaa !5
  %2042 = fmul contract float %2039, %2041
  %2043 = fsub contract float %2038, %2042
  store float %2043, float addrspace(3)* %1972, align 4, !tbaa !5
  %2044 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 14), align 8, !tbaa !5
  %2045 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2046 = load float, float addrspace(3)* %2045, align 4, !tbaa !5
  %2047 = fmul contract float %2044, %2046
  %2048 = fsub contract float %2043, %2047
  store float %2048, float addrspace(3)* %1972, align 4, !tbaa !5
  %2049 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 15), align 4, !tbaa !5
  %2050 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2051 = load float, float addrspace(3)* %2050, align 4, !tbaa !5
  %2052 = fmul contract float %2049, %2051
  %2053 = fsub contract float %2048, %2052
  store float %2053, float addrspace(3)* %1972, align 4, !tbaa !5
  %2054 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 16), align 16, !tbaa !5
  %2055 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2056 = load float, float addrspace(3)* %2055, align 4, !tbaa !5
  %2057 = fmul contract float %2054, %2056
  %2058 = fsub contract float %2053, %2057
  store float %2058, float addrspace(3)* %1972, align 4, !tbaa !5
  %2059 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 17), align 4, !tbaa !5
  %2060 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2061 = load float, float addrspace(3)* %2060, align 4, !tbaa !5
  %2062 = fmul contract float %2059, %2061
  %2063 = fsub contract float %2058, %2062
  store float %2063, float addrspace(3)* %1972, align 4, !tbaa !5
  %2064 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 18), align 8, !tbaa !5
  %2065 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2066 = load float, float addrspace(3)* %2065, align 4, !tbaa !5
  %2067 = fmul contract float %2064, %2066
  %2068 = fsub contract float %2063, %2067
  store float %2068, float addrspace(3)* %1972, align 4, !tbaa !5
  %2069 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 19), align 4, !tbaa !5
  %2070 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2071 = load float, float addrspace(3)* %2070, align 4, !tbaa !5
  %2072 = fmul contract float %2069, %2071
  %2073 = fsub contract float %2068, %2072
  store float %2073, float addrspace(3)* %1972, align 4, !tbaa !5
  %2074 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 20), align 16, !tbaa !5
  %2075 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2076 = load float, float addrspace(3)* %2075, align 4, !tbaa !5
  %2077 = fmul contract float %2074, %2076
  %2078 = fsub contract float %2073, %2077
  store float %2078, float addrspace(3)* %1972, align 4, !tbaa !5
  %2079 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 21), align 4, !tbaa !5
  %2080 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2081 = load float, float addrspace(3)* %2080, align 4, !tbaa !5
  %2082 = fmul contract float %2079, %2081
  %2083 = fsub contract float %2078, %2082
  store float %2083, float addrspace(3)* %1972, align 4, !tbaa !5
  %2084 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %2085 = load float, float addrspace(3)* %2084, align 4, !tbaa !5
  %2086 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 0), align 16, !tbaa !5
  %2087 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %2088 = load float, float addrspace(3)* %2087, align 4, !tbaa !5
  %2089 = fmul contract float %2086, %2088
  %2090 = fsub contract float %2085, %2089
  store float %2090, float addrspace(3)* %2084, align 4, !tbaa !5
  %2091 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 1), align 4, !tbaa !5
  %2092 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %2093 = load float, float addrspace(3)* %2092, align 4, !tbaa !5
  %2094 = fmul contract float %2091, %2093
  %2095 = fsub contract float %2090, %2094
  store float %2095, float addrspace(3)* %2084, align 4, !tbaa !5
  %2096 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 2), align 8, !tbaa !5
  %2097 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %2098 = load float, float addrspace(3)* %2097, align 4, !tbaa !5
  %2099 = fmul contract float %2096, %2098
  %2100 = fsub contract float %2095, %2099
  store float %2100, float addrspace(3)* %2084, align 4, !tbaa !5
  %2101 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 3), align 4, !tbaa !5
  %2102 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %2103 = load float, float addrspace(3)* %2102, align 4, !tbaa !5
  %2104 = fmul contract float %2101, %2103
  %2105 = fsub contract float %2100, %2104
  store float %2105, float addrspace(3)* %2084, align 4, !tbaa !5
  %2106 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 4), align 16, !tbaa !5
  %2107 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %2108 = load float, float addrspace(3)* %2107, align 4, !tbaa !5
  %2109 = fmul contract float %2106, %2108
  %2110 = fsub contract float %2105, %2109
  store float %2110, float addrspace(3)* %2084, align 4, !tbaa !5
  %2111 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 5), align 4, !tbaa !5
  %2112 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2113 = load float, float addrspace(3)* %2112, align 4, !tbaa !5
  %2114 = fmul contract float %2111, %2113
  %2115 = fsub contract float %2110, %2114
  store float %2115, float addrspace(3)* %2084, align 4, !tbaa !5
  %2116 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 6), align 8, !tbaa !5
  %2117 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2118 = load float, float addrspace(3)* %2117, align 4, !tbaa !5
  %2119 = fmul contract float %2116, %2118
  %2120 = fsub contract float %2115, %2119
  store float %2120, float addrspace(3)* %2084, align 4, !tbaa !5
  %2121 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 7), align 4, !tbaa !5
  %2122 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2123 = load float, float addrspace(3)* %2122, align 4, !tbaa !5
  %2124 = fmul contract float %2121, %2123
  %2125 = fsub contract float %2120, %2124
  store float %2125, float addrspace(3)* %2084, align 4, !tbaa !5
  %2126 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 8), align 16, !tbaa !5
  %2127 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2128 = load float, float addrspace(3)* %2127, align 4, !tbaa !5
  %2129 = fmul contract float %2126, %2128
  %2130 = fsub contract float %2125, %2129
  store float %2130, float addrspace(3)* %2084, align 4, !tbaa !5
  %2131 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 9), align 4, !tbaa !5
  %2132 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2133 = load float, float addrspace(3)* %2132, align 4, !tbaa !5
  %2134 = fmul contract float %2131, %2133
  %2135 = fsub contract float %2130, %2134
  store float %2135, float addrspace(3)* %2084, align 4, !tbaa !5
  %2136 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 10), align 8, !tbaa !5
  %2137 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2138 = load float, float addrspace(3)* %2137, align 4, !tbaa !5
  %2139 = fmul contract float %2136, %2138
  %2140 = fsub contract float %2135, %2139
  store float %2140, float addrspace(3)* %2084, align 4, !tbaa !5
  %2141 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 11), align 4, !tbaa !5
  %2142 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2143 = load float, float addrspace(3)* %2142, align 4, !tbaa !5
  %2144 = fmul contract float %2141, %2143
  %2145 = fsub contract float %2140, %2144
  store float %2145, float addrspace(3)* %2084, align 4, !tbaa !5
  %2146 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 12), align 16, !tbaa !5
  %2147 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2148 = load float, float addrspace(3)* %2147, align 4, !tbaa !5
  %2149 = fmul contract float %2146, %2148
  %2150 = fsub contract float %2145, %2149
  store float %2150, float addrspace(3)* %2084, align 4, !tbaa !5
  %2151 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 13), align 4, !tbaa !5
  %2152 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2153 = load float, float addrspace(3)* %2152, align 4, !tbaa !5
  %2154 = fmul contract float %2151, %2153
  %2155 = fsub contract float %2150, %2154
  store float %2155, float addrspace(3)* %2084, align 4, !tbaa !5
  %2156 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 14), align 8, !tbaa !5
  %2157 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2158 = load float, float addrspace(3)* %2157, align 4, !tbaa !5
  %2159 = fmul contract float %2156, %2158
  %2160 = fsub contract float %2155, %2159
  store float %2160, float addrspace(3)* %2084, align 4, !tbaa !5
  %2161 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 15), align 4, !tbaa !5
  %2162 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2163 = load float, float addrspace(3)* %2162, align 4, !tbaa !5
  %2164 = fmul contract float %2161, %2163
  %2165 = fsub contract float %2160, %2164
  store float %2165, float addrspace(3)* %2084, align 4, !tbaa !5
  %2166 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 16), align 16, !tbaa !5
  %2167 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2168 = load float, float addrspace(3)* %2167, align 4, !tbaa !5
  %2169 = fmul contract float %2166, %2168
  %2170 = fsub contract float %2165, %2169
  store float %2170, float addrspace(3)* %2084, align 4, !tbaa !5
  %2171 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 17), align 4, !tbaa !5
  %2172 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2173 = load float, float addrspace(3)* %2172, align 4, !tbaa !5
  %2174 = fmul contract float %2171, %2173
  %2175 = fsub contract float %2170, %2174
  store float %2175, float addrspace(3)* %2084, align 4, !tbaa !5
  %2176 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 18), align 8, !tbaa !5
  %2177 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2178 = load float, float addrspace(3)* %2177, align 4, !tbaa !5
  %2179 = fmul contract float %2176, %2178
  %2180 = fsub contract float %2175, %2179
  store float %2180, float addrspace(3)* %2084, align 4, !tbaa !5
  %2181 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 19), align 4, !tbaa !5
  %2182 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2183 = load float, float addrspace(3)* %2182, align 4, !tbaa !5
  %2184 = fmul contract float %2181, %2183
  %2185 = fsub contract float %2180, %2184
  store float %2185, float addrspace(3)* %2084, align 4, !tbaa !5
  %2186 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 20), align 16, !tbaa !5
  %2187 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2188 = load float, float addrspace(3)* %2187, align 4, !tbaa !5
  %2189 = fmul contract float %2186, %2188
  %2190 = fsub contract float %2185, %2189
  store float %2190, float addrspace(3)* %2084, align 4, !tbaa !5
  %2191 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 21), align 4, !tbaa !5
  %2192 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2193 = load float, float addrspace(3)* %2192, align 4, !tbaa !5
  %2194 = fmul contract float %2191, %2193
  %2195 = fsub contract float %2190, %2194
  store float %2195, float addrspace(3)* %2084, align 4, !tbaa !5
  %2196 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 22), align 8, !tbaa !5
  %2197 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %2198 = load float, float addrspace(3)* %2197, align 4, !tbaa !5
  %2199 = fmul contract float %2196, %2198
  %2200 = fsub contract float %2195, %2199
  store float %2200, float addrspace(3)* %2084, align 4, !tbaa !5
  %2201 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %2202 = load float, float addrspace(3)* %2201, align 4, !tbaa !5
  %2203 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 0), align 16, !tbaa !5
  %2204 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %2205 = load float, float addrspace(3)* %2204, align 4, !tbaa !5
  %2206 = fmul contract float %2203, %2205
  %2207 = fsub contract float %2202, %2206
  store float %2207, float addrspace(3)* %2201, align 4, !tbaa !5
  %2208 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 1), align 4, !tbaa !5
  %2209 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %2210 = load float, float addrspace(3)* %2209, align 4, !tbaa !5
  %2211 = fmul contract float %2208, %2210
  %2212 = fsub contract float %2207, %2211
  store float %2212, float addrspace(3)* %2201, align 4, !tbaa !5
  %2213 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 2), align 8, !tbaa !5
  %2214 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %2215 = load float, float addrspace(3)* %2214, align 4, !tbaa !5
  %2216 = fmul contract float %2213, %2215
  %2217 = fsub contract float %2212, %2216
  store float %2217, float addrspace(3)* %2201, align 4, !tbaa !5
  %2218 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 3), align 4, !tbaa !5
  %2219 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %2220 = load float, float addrspace(3)* %2219, align 4, !tbaa !5
  %2221 = fmul contract float %2218, %2220
  %2222 = fsub contract float %2217, %2221
  store float %2222, float addrspace(3)* %2201, align 4, !tbaa !5
  %2223 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 4), align 16, !tbaa !5
  %2224 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %2225 = load float, float addrspace(3)* %2224, align 4, !tbaa !5
  %2226 = fmul contract float %2223, %2225
  %2227 = fsub contract float %2222, %2226
  store float %2227, float addrspace(3)* %2201, align 4, !tbaa !5
  %2228 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 5), align 4, !tbaa !5
  %2229 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2230 = load float, float addrspace(3)* %2229, align 4, !tbaa !5
  %2231 = fmul contract float %2228, %2230
  %2232 = fsub contract float %2227, %2231
  store float %2232, float addrspace(3)* %2201, align 4, !tbaa !5
  %2233 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 6), align 8, !tbaa !5
  %2234 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2235 = load float, float addrspace(3)* %2234, align 4, !tbaa !5
  %2236 = fmul contract float %2233, %2235
  %2237 = fsub contract float %2232, %2236
  store float %2237, float addrspace(3)* %2201, align 4, !tbaa !5
  %2238 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 7), align 4, !tbaa !5
  %2239 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2240 = load float, float addrspace(3)* %2239, align 4, !tbaa !5
  %2241 = fmul contract float %2238, %2240
  %2242 = fsub contract float %2237, %2241
  store float %2242, float addrspace(3)* %2201, align 4, !tbaa !5
  %2243 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 8), align 16, !tbaa !5
  %2244 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2245 = load float, float addrspace(3)* %2244, align 4, !tbaa !5
  %2246 = fmul contract float %2243, %2245
  %2247 = fsub contract float %2242, %2246
  store float %2247, float addrspace(3)* %2201, align 4, !tbaa !5
  %2248 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 9), align 4, !tbaa !5
  %2249 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2250 = load float, float addrspace(3)* %2249, align 4, !tbaa !5
  %2251 = fmul contract float %2248, %2250
  %2252 = fsub contract float %2247, %2251
  store float %2252, float addrspace(3)* %2201, align 4, !tbaa !5
  %2253 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 10), align 8, !tbaa !5
  %2254 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2255 = load float, float addrspace(3)* %2254, align 4, !tbaa !5
  %2256 = fmul contract float %2253, %2255
  %2257 = fsub contract float %2252, %2256
  store float %2257, float addrspace(3)* %2201, align 4, !tbaa !5
  %2258 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 11), align 4, !tbaa !5
  %2259 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2260 = load float, float addrspace(3)* %2259, align 4, !tbaa !5
  %2261 = fmul contract float %2258, %2260
  %2262 = fsub contract float %2257, %2261
  store float %2262, float addrspace(3)* %2201, align 4, !tbaa !5
  %2263 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 12), align 16, !tbaa !5
  %2264 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2265 = load float, float addrspace(3)* %2264, align 4, !tbaa !5
  %2266 = fmul contract float %2263, %2265
  %2267 = fsub contract float %2262, %2266
  store float %2267, float addrspace(3)* %2201, align 4, !tbaa !5
  %2268 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 13), align 4, !tbaa !5
  %2269 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2270 = load float, float addrspace(3)* %2269, align 4, !tbaa !5
  %2271 = fmul contract float %2268, %2270
  %2272 = fsub contract float %2267, %2271
  store float %2272, float addrspace(3)* %2201, align 4, !tbaa !5
  %2273 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 14), align 8, !tbaa !5
  %2274 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2275 = load float, float addrspace(3)* %2274, align 4, !tbaa !5
  %2276 = fmul contract float %2273, %2275
  %2277 = fsub contract float %2272, %2276
  store float %2277, float addrspace(3)* %2201, align 4, !tbaa !5
  %2278 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 15), align 4, !tbaa !5
  %2279 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2280 = load float, float addrspace(3)* %2279, align 4, !tbaa !5
  %2281 = fmul contract float %2278, %2280
  %2282 = fsub contract float %2277, %2281
  store float %2282, float addrspace(3)* %2201, align 4, !tbaa !5
  %2283 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 16), align 16, !tbaa !5
  %2284 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2285 = load float, float addrspace(3)* %2284, align 4, !tbaa !5
  %2286 = fmul contract float %2283, %2285
  %2287 = fsub contract float %2282, %2286
  store float %2287, float addrspace(3)* %2201, align 4, !tbaa !5
  %2288 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 17), align 4, !tbaa !5
  %2289 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2290 = load float, float addrspace(3)* %2289, align 4, !tbaa !5
  %2291 = fmul contract float %2288, %2290
  %2292 = fsub contract float %2287, %2291
  store float %2292, float addrspace(3)* %2201, align 4, !tbaa !5
  %2293 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 18), align 8, !tbaa !5
  %2294 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2295 = load float, float addrspace(3)* %2294, align 4, !tbaa !5
  %2296 = fmul contract float %2293, %2295
  %2297 = fsub contract float %2292, %2296
  store float %2297, float addrspace(3)* %2201, align 4, !tbaa !5
  %2298 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 19), align 4, !tbaa !5
  %2299 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2300 = load float, float addrspace(3)* %2299, align 4, !tbaa !5
  %2301 = fmul contract float %2298, %2300
  %2302 = fsub contract float %2297, %2301
  store float %2302, float addrspace(3)* %2201, align 4, !tbaa !5
  %2303 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 20), align 16, !tbaa !5
  %2304 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2305 = load float, float addrspace(3)* %2304, align 4, !tbaa !5
  %2306 = fmul contract float %2303, %2305
  %2307 = fsub contract float %2302, %2306
  store float %2307, float addrspace(3)* %2201, align 4, !tbaa !5
  %2308 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 21), align 4, !tbaa !5
  %2309 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2310 = load float, float addrspace(3)* %2309, align 4, !tbaa !5
  %2311 = fmul contract float %2308, %2310
  %2312 = fsub contract float %2307, %2311
  store float %2312, float addrspace(3)* %2201, align 4, !tbaa !5
  %2313 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 22), align 8, !tbaa !5
  %2314 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %2315 = load float, float addrspace(3)* %2314, align 4, !tbaa !5
  %2316 = fmul contract float %2313, %2315
  %2317 = fsub contract float %2312, %2316
  store float %2317, float addrspace(3)* %2201, align 4, !tbaa !5
  %2318 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 23), align 4, !tbaa !5
  %2319 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %2320 = load float, float addrspace(3)* %2319, align 4, !tbaa !5
  %2321 = fmul contract float %2318, %2320
  %2322 = fsub contract float %2317, %2321
  store float %2322, float addrspace(3)* %2201, align 4, !tbaa !5
  %2323 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %2324 = load float, float addrspace(3)* %2323, align 4, !tbaa !5
  %2325 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 0), align 16, !tbaa !5
  %2326 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %2327 = load float, float addrspace(3)* %2326, align 4, !tbaa !5
  %2328 = fmul contract float %2325, %2327
  %2329 = fsub contract float %2324, %2328
  store float %2329, float addrspace(3)* %2323, align 4, !tbaa !5
  %2330 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 1), align 4, !tbaa !5
  %2331 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %2332 = load float, float addrspace(3)* %2331, align 4, !tbaa !5
  %2333 = fmul contract float %2330, %2332
  %2334 = fsub contract float %2329, %2333
  store float %2334, float addrspace(3)* %2323, align 4, !tbaa !5
  %2335 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 2), align 8, !tbaa !5
  %2336 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %2337 = load float, float addrspace(3)* %2336, align 4, !tbaa !5
  %2338 = fmul contract float %2335, %2337
  %2339 = fsub contract float %2334, %2338
  store float %2339, float addrspace(3)* %2323, align 4, !tbaa !5
  %2340 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 3), align 4, !tbaa !5
  %2341 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %2342 = load float, float addrspace(3)* %2341, align 4, !tbaa !5
  %2343 = fmul contract float %2340, %2342
  %2344 = fsub contract float %2339, %2343
  store float %2344, float addrspace(3)* %2323, align 4, !tbaa !5
  %2345 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 4), align 16, !tbaa !5
  %2346 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %2347 = load float, float addrspace(3)* %2346, align 4, !tbaa !5
  %2348 = fmul contract float %2345, %2347
  %2349 = fsub contract float %2344, %2348
  store float %2349, float addrspace(3)* %2323, align 4, !tbaa !5
  %2350 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 5), align 4, !tbaa !5
  %2351 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2352 = load float, float addrspace(3)* %2351, align 4, !tbaa !5
  %2353 = fmul contract float %2350, %2352
  %2354 = fsub contract float %2349, %2353
  store float %2354, float addrspace(3)* %2323, align 4, !tbaa !5
  %2355 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 6), align 8, !tbaa !5
  %2356 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2357 = load float, float addrspace(3)* %2356, align 4, !tbaa !5
  %2358 = fmul contract float %2355, %2357
  %2359 = fsub contract float %2354, %2358
  store float %2359, float addrspace(3)* %2323, align 4, !tbaa !5
  %2360 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 7), align 4, !tbaa !5
  %2361 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2362 = load float, float addrspace(3)* %2361, align 4, !tbaa !5
  %2363 = fmul contract float %2360, %2362
  %2364 = fsub contract float %2359, %2363
  store float %2364, float addrspace(3)* %2323, align 4, !tbaa !5
  %2365 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 8), align 16, !tbaa !5
  %2366 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2367 = load float, float addrspace(3)* %2366, align 4, !tbaa !5
  %2368 = fmul contract float %2365, %2367
  %2369 = fsub contract float %2364, %2368
  store float %2369, float addrspace(3)* %2323, align 4, !tbaa !5
  %2370 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 9), align 4, !tbaa !5
  %2371 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2372 = load float, float addrspace(3)* %2371, align 4, !tbaa !5
  %2373 = fmul contract float %2370, %2372
  %2374 = fsub contract float %2369, %2373
  store float %2374, float addrspace(3)* %2323, align 4, !tbaa !5
  %2375 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 10), align 8, !tbaa !5
  %2376 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2377 = load float, float addrspace(3)* %2376, align 4, !tbaa !5
  %2378 = fmul contract float %2375, %2377
  %2379 = fsub contract float %2374, %2378
  store float %2379, float addrspace(3)* %2323, align 4, !tbaa !5
  %2380 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 11), align 4, !tbaa !5
  %2381 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2382 = load float, float addrspace(3)* %2381, align 4, !tbaa !5
  %2383 = fmul contract float %2380, %2382
  %2384 = fsub contract float %2379, %2383
  store float %2384, float addrspace(3)* %2323, align 4, !tbaa !5
  %2385 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 12), align 16, !tbaa !5
  %2386 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2387 = load float, float addrspace(3)* %2386, align 4, !tbaa !5
  %2388 = fmul contract float %2385, %2387
  %2389 = fsub contract float %2384, %2388
  store float %2389, float addrspace(3)* %2323, align 4, !tbaa !5
  %2390 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 13), align 4, !tbaa !5
  %2391 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2392 = load float, float addrspace(3)* %2391, align 4, !tbaa !5
  %2393 = fmul contract float %2390, %2392
  %2394 = fsub contract float %2389, %2393
  store float %2394, float addrspace(3)* %2323, align 4, !tbaa !5
  %2395 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 14), align 8, !tbaa !5
  %2396 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2397 = load float, float addrspace(3)* %2396, align 4, !tbaa !5
  %2398 = fmul contract float %2395, %2397
  %2399 = fsub contract float %2394, %2398
  store float %2399, float addrspace(3)* %2323, align 4, !tbaa !5
  %2400 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 15), align 4, !tbaa !5
  %2401 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2402 = load float, float addrspace(3)* %2401, align 4, !tbaa !5
  %2403 = fmul contract float %2400, %2402
  %2404 = fsub contract float %2399, %2403
  store float %2404, float addrspace(3)* %2323, align 4, !tbaa !5
  %2405 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 16), align 16, !tbaa !5
  %2406 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2407 = load float, float addrspace(3)* %2406, align 4, !tbaa !5
  %2408 = fmul contract float %2405, %2407
  %2409 = fsub contract float %2404, %2408
  store float %2409, float addrspace(3)* %2323, align 4, !tbaa !5
  %2410 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 17), align 4, !tbaa !5
  %2411 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2412 = load float, float addrspace(3)* %2411, align 4, !tbaa !5
  %2413 = fmul contract float %2410, %2412
  %2414 = fsub contract float %2409, %2413
  store float %2414, float addrspace(3)* %2323, align 4, !tbaa !5
  %2415 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 18), align 8, !tbaa !5
  %2416 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2417 = load float, float addrspace(3)* %2416, align 4, !tbaa !5
  %2418 = fmul contract float %2415, %2417
  %2419 = fsub contract float %2414, %2418
  store float %2419, float addrspace(3)* %2323, align 4, !tbaa !5
  %2420 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 19), align 4, !tbaa !5
  %2421 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2422 = load float, float addrspace(3)* %2421, align 4, !tbaa !5
  %2423 = fmul contract float %2420, %2422
  %2424 = fsub contract float %2419, %2423
  store float %2424, float addrspace(3)* %2323, align 4, !tbaa !5
  %2425 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 20), align 16, !tbaa !5
  %2426 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2427 = load float, float addrspace(3)* %2426, align 4, !tbaa !5
  %2428 = fmul contract float %2425, %2427
  %2429 = fsub contract float %2424, %2428
  store float %2429, float addrspace(3)* %2323, align 4, !tbaa !5
  %2430 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 21), align 4, !tbaa !5
  %2431 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2432 = load float, float addrspace(3)* %2431, align 4, !tbaa !5
  %2433 = fmul contract float %2430, %2432
  %2434 = fsub contract float %2429, %2433
  store float %2434, float addrspace(3)* %2323, align 4, !tbaa !5
  %2435 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 22), align 8, !tbaa !5
  %2436 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %2437 = load float, float addrspace(3)* %2436, align 4, !tbaa !5
  %2438 = fmul contract float %2435, %2437
  %2439 = fsub contract float %2434, %2438
  store float %2439, float addrspace(3)* %2323, align 4, !tbaa !5
  %2440 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 23), align 4, !tbaa !5
  %2441 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %2442 = load float, float addrspace(3)* %2441, align 4, !tbaa !5
  %2443 = fmul contract float %2440, %2442
  %2444 = fsub contract float %2439, %2443
  store float %2444, float addrspace(3)* %2323, align 4, !tbaa !5
  %2445 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 24), align 16, !tbaa !5
  %2446 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %2447 = load float, float addrspace(3)* %2446, align 4, !tbaa !5
  %2448 = fmul contract float %2445, %2447
  %2449 = fsub contract float %2444, %2448
  store float %2449, float addrspace(3)* %2323, align 4, !tbaa !5
  %2450 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %2451 = load float, float addrspace(3)* %2450, align 4, !tbaa !5
  %2452 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 0), align 16, !tbaa !5
  %2453 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %2454 = load float, float addrspace(3)* %2453, align 4, !tbaa !5
  %2455 = fmul contract float %2452, %2454
  %2456 = fsub contract float %2451, %2455
  store float %2456, float addrspace(3)* %2450, align 4, !tbaa !5
  %2457 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 1), align 4, !tbaa !5
  %2458 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %2459 = load float, float addrspace(3)* %2458, align 4, !tbaa !5
  %2460 = fmul contract float %2457, %2459
  %2461 = fsub contract float %2456, %2460
  store float %2461, float addrspace(3)* %2450, align 4, !tbaa !5
  %2462 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 2), align 8, !tbaa !5
  %2463 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %2464 = load float, float addrspace(3)* %2463, align 4, !tbaa !5
  %2465 = fmul contract float %2462, %2464
  %2466 = fsub contract float %2461, %2465
  store float %2466, float addrspace(3)* %2450, align 4, !tbaa !5
  %2467 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 3), align 4, !tbaa !5
  %2468 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %2469 = load float, float addrspace(3)* %2468, align 4, !tbaa !5
  %2470 = fmul contract float %2467, %2469
  %2471 = fsub contract float %2466, %2470
  store float %2471, float addrspace(3)* %2450, align 4, !tbaa !5
  %2472 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 4), align 16, !tbaa !5
  %2473 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %2474 = load float, float addrspace(3)* %2473, align 4, !tbaa !5
  %2475 = fmul contract float %2472, %2474
  %2476 = fsub contract float %2471, %2475
  store float %2476, float addrspace(3)* %2450, align 4, !tbaa !5
  %2477 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 5), align 4, !tbaa !5
  %2478 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2479 = load float, float addrspace(3)* %2478, align 4, !tbaa !5
  %2480 = fmul contract float %2477, %2479
  %2481 = fsub contract float %2476, %2480
  store float %2481, float addrspace(3)* %2450, align 4, !tbaa !5
  %2482 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 6), align 8, !tbaa !5
  %2483 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2484 = load float, float addrspace(3)* %2483, align 4, !tbaa !5
  %2485 = fmul contract float %2482, %2484
  %2486 = fsub contract float %2481, %2485
  store float %2486, float addrspace(3)* %2450, align 4, !tbaa !5
  %2487 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 7), align 4, !tbaa !5
  %2488 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2489 = load float, float addrspace(3)* %2488, align 4, !tbaa !5
  %2490 = fmul contract float %2487, %2489
  %2491 = fsub contract float %2486, %2490
  store float %2491, float addrspace(3)* %2450, align 4, !tbaa !5
  %2492 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 8), align 16, !tbaa !5
  %2493 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2494 = load float, float addrspace(3)* %2493, align 4, !tbaa !5
  %2495 = fmul contract float %2492, %2494
  %2496 = fsub contract float %2491, %2495
  store float %2496, float addrspace(3)* %2450, align 4, !tbaa !5
  %2497 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 9), align 4, !tbaa !5
  %2498 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2499 = load float, float addrspace(3)* %2498, align 4, !tbaa !5
  %2500 = fmul contract float %2497, %2499
  %2501 = fsub contract float %2496, %2500
  store float %2501, float addrspace(3)* %2450, align 4, !tbaa !5
  %2502 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 10), align 8, !tbaa !5
  %2503 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2504 = load float, float addrspace(3)* %2503, align 4, !tbaa !5
  %2505 = fmul contract float %2502, %2504
  %2506 = fsub contract float %2501, %2505
  store float %2506, float addrspace(3)* %2450, align 4, !tbaa !5
  %2507 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 11), align 4, !tbaa !5
  %2508 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2509 = load float, float addrspace(3)* %2508, align 4, !tbaa !5
  %2510 = fmul contract float %2507, %2509
  %2511 = fsub contract float %2506, %2510
  store float %2511, float addrspace(3)* %2450, align 4, !tbaa !5
  %2512 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 12), align 16, !tbaa !5
  %2513 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2514 = load float, float addrspace(3)* %2513, align 4, !tbaa !5
  %2515 = fmul contract float %2512, %2514
  %2516 = fsub contract float %2511, %2515
  store float %2516, float addrspace(3)* %2450, align 4, !tbaa !5
  %2517 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 13), align 4, !tbaa !5
  %2518 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2519 = load float, float addrspace(3)* %2518, align 4, !tbaa !5
  %2520 = fmul contract float %2517, %2519
  %2521 = fsub contract float %2516, %2520
  store float %2521, float addrspace(3)* %2450, align 4, !tbaa !5
  %2522 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 14), align 8, !tbaa !5
  %2523 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2524 = load float, float addrspace(3)* %2523, align 4, !tbaa !5
  %2525 = fmul contract float %2522, %2524
  %2526 = fsub contract float %2521, %2525
  store float %2526, float addrspace(3)* %2450, align 4, !tbaa !5
  %2527 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 15), align 4, !tbaa !5
  %2528 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2529 = load float, float addrspace(3)* %2528, align 4, !tbaa !5
  %2530 = fmul contract float %2527, %2529
  %2531 = fsub contract float %2526, %2530
  store float %2531, float addrspace(3)* %2450, align 4, !tbaa !5
  %2532 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 16), align 16, !tbaa !5
  %2533 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2534 = load float, float addrspace(3)* %2533, align 4, !tbaa !5
  %2535 = fmul contract float %2532, %2534
  %2536 = fsub contract float %2531, %2535
  store float %2536, float addrspace(3)* %2450, align 4, !tbaa !5
  %2537 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 17), align 4, !tbaa !5
  %2538 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2539 = load float, float addrspace(3)* %2538, align 4, !tbaa !5
  %2540 = fmul contract float %2537, %2539
  %2541 = fsub contract float %2536, %2540
  store float %2541, float addrspace(3)* %2450, align 4, !tbaa !5
  %2542 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 18), align 8, !tbaa !5
  %2543 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2544 = load float, float addrspace(3)* %2543, align 4, !tbaa !5
  %2545 = fmul contract float %2542, %2544
  %2546 = fsub contract float %2541, %2545
  store float %2546, float addrspace(3)* %2450, align 4, !tbaa !5
  %2547 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 19), align 4, !tbaa !5
  %2548 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2549 = load float, float addrspace(3)* %2548, align 4, !tbaa !5
  %2550 = fmul contract float %2547, %2549
  %2551 = fsub contract float %2546, %2550
  store float %2551, float addrspace(3)* %2450, align 4, !tbaa !5
  %2552 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 20), align 16, !tbaa !5
  %2553 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2554 = load float, float addrspace(3)* %2553, align 4, !tbaa !5
  %2555 = fmul contract float %2552, %2554
  %2556 = fsub contract float %2551, %2555
  store float %2556, float addrspace(3)* %2450, align 4, !tbaa !5
  %2557 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 21), align 4, !tbaa !5
  %2558 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2559 = load float, float addrspace(3)* %2558, align 4, !tbaa !5
  %2560 = fmul contract float %2557, %2559
  %2561 = fsub contract float %2556, %2560
  store float %2561, float addrspace(3)* %2450, align 4, !tbaa !5
  %2562 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 22), align 8, !tbaa !5
  %2563 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %2564 = load float, float addrspace(3)* %2563, align 4, !tbaa !5
  %2565 = fmul contract float %2562, %2564
  %2566 = fsub contract float %2561, %2565
  store float %2566, float addrspace(3)* %2450, align 4, !tbaa !5
  %2567 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 23), align 4, !tbaa !5
  %2568 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %2569 = load float, float addrspace(3)* %2568, align 4, !tbaa !5
  %2570 = fmul contract float %2567, %2569
  %2571 = fsub contract float %2566, %2570
  store float %2571, float addrspace(3)* %2450, align 4, !tbaa !5
  %2572 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 24), align 16, !tbaa !5
  %2573 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %2574 = load float, float addrspace(3)* %2573, align 4, !tbaa !5
  %2575 = fmul contract float %2572, %2574
  %2576 = fsub contract float %2571, %2575
  store float %2576, float addrspace(3)* %2450, align 4, !tbaa !5
  %2577 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 25), align 4, !tbaa !5
  %2578 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %2579 = load float, float addrspace(3)* %2578, align 4, !tbaa !5
  %2580 = fmul contract float %2577, %2579
  %2581 = fsub contract float %2576, %2580
  store float %2581, float addrspace(3)* %2450, align 4, !tbaa !5
  %2582 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 27, i32 %4
  %2583 = load float, float addrspace(3)* %2582, align 4, !tbaa !5
  %2584 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 0), align 16, !tbaa !5
  %2585 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %2586 = load float, float addrspace(3)* %2585, align 4, !tbaa !5
  %2587 = fmul contract float %2584, %2586
  %2588 = fsub contract float %2583, %2587
  store float %2588, float addrspace(3)* %2582, align 4, !tbaa !5
  %2589 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 1), align 4, !tbaa !5
  %2590 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %2591 = load float, float addrspace(3)* %2590, align 4, !tbaa !5
  %2592 = fmul contract float %2589, %2591
  %2593 = fsub contract float %2588, %2592
  store float %2593, float addrspace(3)* %2582, align 4, !tbaa !5
  %2594 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 2), align 8, !tbaa !5
  %2595 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %2596 = load float, float addrspace(3)* %2595, align 4, !tbaa !5
  %2597 = fmul contract float %2594, %2596
  %2598 = fsub contract float %2593, %2597
  store float %2598, float addrspace(3)* %2582, align 4, !tbaa !5
  %2599 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 3), align 4, !tbaa !5
  %2600 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %2601 = load float, float addrspace(3)* %2600, align 4, !tbaa !5
  %2602 = fmul contract float %2599, %2601
  %2603 = fsub contract float %2598, %2602
  store float %2603, float addrspace(3)* %2582, align 4, !tbaa !5
  %2604 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 4), align 16, !tbaa !5
  %2605 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %2606 = load float, float addrspace(3)* %2605, align 4, !tbaa !5
  %2607 = fmul contract float %2604, %2606
  %2608 = fsub contract float %2603, %2607
  store float %2608, float addrspace(3)* %2582, align 4, !tbaa !5
  %2609 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 5), align 4, !tbaa !5
  %2610 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2611 = load float, float addrspace(3)* %2610, align 4, !tbaa !5
  %2612 = fmul contract float %2609, %2611
  %2613 = fsub contract float %2608, %2612
  store float %2613, float addrspace(3)* %2582, align 4, !tbaa !5
  %2614 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 6), align 8, !tbaa !5
  %2615 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2616 = load float, float addrspace(3)* %2615, align 4, !tbaa !5
  %2617 = fmul contract float %2614, %2616
  %2618 = fsub contract float %2613, %2617
  store float %2618, float addrspace(3)* %2582, align 4, !tbaa !5
  %2619 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 7), align 4, !tbaa !5
  %2620 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2621 = load float, float addrspace(3)* %2620, align 4, !tbaa !5
  %2622 = fmul contract float %2619, %2621
  %2623 = fsub contract float %2618, %2622
  store float %2623, float addrspace(3)* %2582, align 4, !tbaa !5
  %2624 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 8), align 16, !tbaa !5
  %2625 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2626 = load float, float addrspace(3)* %2625, align 4, !tbaa !5
  %2627 = fmul contract float %2624, %2626
  %2628 = fsub contract float %2623, %2627
  store float %2628, float addrspace(3)* %2582, align 4, !tbaa !5
  %2629 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 9), align 4, !tbaa !5
  %2630 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2631 = load float, float addrspace(3)* %2630, align 4, !tbaa !5
  %2632 = fmul contract float %2629, %2631
  %2633 = fsub contract float %2628, %2632
  store float %2633, float addrspace(3)* %2582, align 4, !tbaa !5
  %2634 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 10), align 8, !tbaa !5
  %2635 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2636 = load float, float addrspace(3)* %2635, align 4, !tbaa !5
  %2637 = fmul contract float %2634, %2636
  %2638 = fsub contract float %2633, %2637
  store float %2638, float addrspace(3)* %2582, align 4, !tbaa !5
  %2639 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 11), align 4, !tbaa !5
  %2640 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2641 = load float, float addrspace(3)* %2640, align 4, !tbaa !5
  %2642 = fmul contract float %2639, %2641
  %2643 = fsub contract float %2638, %2642
  store float %2643, float addrspace(3)* %2582, align 4, !tbaa !5
  %2644 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 12), align 16, !tbaa !5
  %2645 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2646 = load float, float addrspace(3)* %2645, align 4, !tbaa !5
  %2647 = fmul contract float %2644, %2646
  %2648 = fsub contract float %2643, %2647
  store float %2648, float addrspace(3)* %2582, align 4, !tbaa !5
  %2649 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 13), align 4, !tbaa !5
  %2650 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2651 = load float, float addrspace(3)* %2650, align 4, !tbaa !5
  %2652 = fmul contract float %2649, %2651
  %2653 = fsub contract float %2648, %2652
  store float %2653, float addrspace(3)* %2582, align 4, !tbaa !5
  %2654 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 14), align 8, !tbaa !5
  %2655 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2656 = load float, float addrspace(3)* %2655, align 4, !tbaa !5
  %2657 = fmul contract float %2654, %2656
  %2658 = fsub contract float %2653, %2657
  store float %2658, float addrspace(3)* %2582, align 4, !tbaa !5
  %2659 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 15), align 4, !tbaa !5
  %2660 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2661 = load float, float addrspace(3)* %2660, align 4, !tbaa !5
  %2662 = fmul contract float %2659, %2661
  %2663 = fsub contract float %2658, %2662
  store float %2663, float addrspace(3)* %2582, align 4, !tbaa !5
  %2664 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 16), align 16, !tbaa !5
  %2665 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2666 = load float, float addrspace(3)* %2665, align 4, !tbaa !5
  %2667 = fmul contract float %2664, %2666
  %2668 = fsub contract float %2663, %2667
  store float %2668, float addrspace(3)* %2582, align 4, !tbaa !5
  %2669 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 17), align 4, !tbaa !5
  %2670 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2671 = load float, float addrspace(3)* %2670, align 4, !tbaa !5
  %2672 = fmul contract float %2669, %2671
  %2673 = fsub contract float %2668, %2672
  store float %2673, float addrspace(3)* %2582, align 4, !tbaa !5
  %2674 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 18), align 8, !tbaa !5
  %2675 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2676 = load float, float addrspace(3)* %2675, align 4, !tbaa !5
  %2677 = fmul contract float %2674, %2676
  %2678 = fsub contract float %2673, %2677
  store float %2678, float addrspace(3)* %2582, align 4, !tbaa !5
  %2679 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 19), align 4, !tbaa !5
  %2680 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2681 = load float, float addrspace(3)* %2680, align 4, !tbaa !5
  %2682 = fmul contract float %2679, %2681
  %2683 = fsub contract float %2678, %2682
  store float %2683, float addrspace(3)* %2582, align 4, !tbaa !5
  %2684 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 20), align 16, !tbaa !5
  %2685 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2686 = load float, float addrspace(3)* %2685, align 4, !tbaa !5
  %2687 = fmul contract float %2684, %2686
  %2688 = fsub contract float %2683, %2687
  store float %2688, float addrspace(3)* %2582, align 4, !tbaa !5
  %2689 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 21), align 4, !tbaa !5
  %2690 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2691 = load float, float addrspace(3)* %2690, align 4, !tbaa !5
  %2692 = fmul contract float %2689, %2691
  %2693 = fsub contract float %2688, %2692
  store float %2693, float addrspace(3)* %2582, align 4, !tbaa !5
  %2694 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 22), align 8, !tbaa !5
  %2695 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %2696 = load float, float addrspace(3)* %2695, align 4, !tbaa !5
  %2697 = fmul contract float %2694, %2696
  %2698 = fsub contract float %2693, %2697
  store float %2698, float addrspace(3)* %2582, align 4, !tbaa !5
  %2699 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 23), align 4, !tbaa !5
  %2700 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %2701 = load float, float addrspace(3)* %2700, align 4, !tbaa !5
  %2702 = fmul contract float %2699, %2701
  %2703 = fsub contract float %2698, %2702
  store float %2703, float addrspace(3)* %2582, align 4, !tbaa !5
  %2704 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 24), align 16, !tbaa !5
  %2705 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %2706 = load float, float addrspace(3)* %2705, align 4, !tbaa !5
  %2707 = fmul contract float %2704, %2706
  %2708 = fsub contract float %2703, %2707
  store float %2708, float addrspace(3)* %2582, align 4, !tbaa !5
  %2709 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 25), align 4, !tbaa !5
  %2710 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %2711 = load float, float addrspace(3)* %2710, align 4, !tbaa !5
  %2712 = fmul contract float %2709, %2711
  %2713 = fsub contract float %2708, %2712
  store float %2713, float addrspace(3)* %2582, align 4, !tbaa !5
  %2714 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 26), align 8, !tbaa !5
  %2715 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %2716 = load float, float addrspace(3)* %2715, align 4, !tbaa !5
  %2717 = fmul contract float %2714, %2716
  %2718 = fsub contract float %2713, %2717
  store float %2718, float addrspace(3)* %2582, align 4, !tbaa !5
  %2719 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 28, i32 %4
  %2720 = load float, float addrspace(3)* %2719, align 4, !tbaa !5
  %2721 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 0), align 16, !tbaa !5
  %2722 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %2723 = load float, float addrspace(3)* %2722, align 4, !tbaa !5
  %2724 = fmul contract float %2721, %2723
  %2725 = fsub contract float %2720, %2724
  store float %2725, float addrspace(3)* %2719, align 4, !tbaa !5
  %2726 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 1), align 4, !tbaa !5
  %2727 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %2728 = load float, float addrspace(3)* %2727, align 4, !tbaa !5
  %2729 = fmul contract float %2726, %2728
  %2730 = fsub contract float %2725, %2729
  store float %2730, float addrspace(3)* %2719, align 4, !tbaa !5
  %2731 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 2), align 8, !tbaa !5
  %2732 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %2733 = load float, float addrspace(3)* %2732, align 4, !tbaa !5
  %2734 = fmul contract float %2731, %2733
  %2735 = fsub contract float %2730, %2734
  store float %2735, float addrspace(3)* %2719, align 4, !tbaa !5
  %2736 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 3), align 4, !tbaa !5
  %2737 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %2738 = load float, float addrspace(3)* %2737, align 4, !tbaa !5
  %2739 = fmul contract float %2736, %2738
  %2740 = fsub contract float %2735, %2739
  store float %2740, float addrspace(3)* %2719, align 4, !tbaa !5
  %2741 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 4), align 16, !tbaa !5
  %2742 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %2743 = load float, float addrspace(3)* %2742, align 4, !tbaa !5
  %2744 = fmul contract float %2741, %2743
  %2745 = fsub contract float %2740, %2744
  store float %2745, float addrspace(3)* %2719, align 4, !tbaa !5
  %2746 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 5), align 4, !tbaa !5
  %2747 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2748 = load float, float addrspace(3)* %2747, align 4, !tbaa !5
  %2749 = fmul contract float %2746, %2748
  %2750 = fsub contract float %2745, %2749
  store float %2750, float addrspace(3)* %2719, align 4, !tbaa !5
  %2751 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 6), align 8, !tbaa !5
  %2752 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2753 = load float, float addrspace(3)* %2752, align 4, !tbaa !5
  %2754 = fmul contract float %2751, %2753
  %2755 = fsub contract float %2750, %2754
  store float %2755, float addrspace(3)* %2719, align 4, !tbaa !5
  %2756 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 7), align 4, !tbaa !5
  %2757 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2758 = load float, float addrspace(3)* %2757, align 4, !tbaa !5
  %2759 = fmul contract float %2756, %2758
  %2760 = fsub contract float %2755, %2759
  store float %2760, float addrspace(3)* %2719, align 4, !tbaa !5
  %2761 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 8), align 16, !tbaa !5
  %2762 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2763 = load float, float addrspace(3)* %2762, align 4, !tbaa !5
  %2764 = fmul contract float %2761, %2763
  %2765 = fsub contract float %2760, %2764
  store float %2765, float addrspace(3)* %2719, align 4, !tbaa !5
  %2766 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 9), align 4, !tbaa !5
  %2767 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2768 = load float, float addrspace(3)* %2767, align 4, !tbaa !5
  %2769 = fmul contract float %2766, %2768
  %2770 = fsub contract float %2765, %2769
  store float %2770, float addrspace(3)* %2719, align 4, !tbaa !5
  %2771 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 10), align 8, !tbaa !5
  %2772 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2773 = load float, float addrspace(3)* %2772, align 4, !tbaa !5
  %2774 = fmul contract float %2771, %2773
  %2775 = fsub contract float %2770, %2774
  store float %2775, float addrspace(3)* %2719, align 4, !tbaa !5
  %2776 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 11), align 4, !tbaa !5
  %2777 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2778 = load float, float addrspace(3)* %2777, align 4, !tbaa !5
  %2779 = fmul contract float %2776, %2778
  %2780 = fsub contract float %2775, %2779
  store float %2780, float addrspace(3)* %2719, align 4, !tbaa !5
  %2781 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 12), align 16, !tbaa !5
  %2782 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2783 = load float, float addrspace(3)* %2782, align 4, !tbaa !5
  %2784 = fmul contract float %2781, %2783
  %2785 = fsub contract float %2780, %2784
  store float %2785, float addrspace(3)* %2719, align 4, !tbaa !5
  %2786 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 13), align 4, !tbaa !5
  %2787 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2788 = load float, float addrspace(3)* %2787, align 4, !tbaa !5
  %2789 = fmul contract float %2786, %2788
  %2790 = fsub contract float %2785, %2789
  store float %2790, float addrspace(3)* %2719, align 4, !tbaa !5
  %2791 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 14), align 8, !tbaa !5
  %2792 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2793 = load float, float addrspace(3)* %2792, align 4, !tbaa !5
  %2794 = fmul contract float %2791, %2793
  %2795 = fsub contract float %2790, %2794
  store float %2795, float addrspace(3)* %2719, align 4, !tbaa !5
  %2796 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 15), align 4, !tbaa !5
  %2797 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2798 = load float, float addrspace(3)* %2797, align 4, !tbaa !5
  %2799 = fmul contract float %2796, %2798
  %2800 = fsub contract float %2795, %2799
  store float %2800, float addrspace(3)* %2719, align 4, !tbaa !5
  %2801 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 16), align 16, !tbaa !5
  %2802 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2803 = load float, float addrspace(3)* %2802, align 4, !tbaa !5
  %2804 = fmul contract float %2801, %2803
  %2805 = fsub contract float %2800, %2804
  store float %2805, float addrspace(3)* %2719, align 4, !tbaa !5
  %2806 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 17), align 4, !tbaa !5
  %2807 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2808 = load float, float addrspace(3)* %2807, align 4, !tbaa !5
  %2809 = fmul contract float %2806, %2808
  %2810 = fsub contract float %2805, %2809
  store float %2810, float addrspace(3)* %2719, align 4, !tbaa !5
  %2811 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 18), align 8, !tbaa !5
  %2812 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2813 = load float, float addrspace(3)* %2812, align 4, !tbaa !5
  %2814 = fmul contract float %2811, %2813
  %2815 = fsub contract float %2810, %2814
  store float %2815, float addrspace(3)* %2719, align 4, !tbaa !5
  %2816 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 19), align 4, !tbaa !5
  %2817 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2818 = load float, float addrspace(3)* %2817, align 4, !tbaa !5
  %2819 = fmul contract float %2816, %2818
  %2820 = fsub contract float %2815, %2819
  store float %2820, float addrspace(3)* %2719, align 4, !tbaa !5
  %2821 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 20), align 16, !tbaa !5
  %2822 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2823 = load float, float addrspace(3)* %2822, align 4, !tbaa !5
  %2824 = fmul contract float %2821, %2823
  %2825 = fsub contract float %2820, %2824
  store float %2825, float addrspace(3)* %2719, align 4, !tbaa !5
  %2826 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 21), align 4, !tbaa !5
  %2827 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2828 = load float, float addrspace(3)* %2827, align 4, !tbaa !5
  %2829 = fmul contract float %2826, %2828
  %2830 = fsub contract float %2825, %2829
  store float %2830, float addrspace(3)* %2719, align 4, !tbaa !5
  %2831 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 22), align 8, !tbaa !5
  %2832 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %2833 = load float, float addrspace(3)* %2832, align 4, !tbaa !5
  %2834 = fmul contract float %2831, %2833
  %2835 = fsub contract float %2830, %2834
  store float %2835, float addrspace(3)* %2719, align 4, !tbaa !5
  %2836 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 23), align 4, !tbaa !5
  %2837 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %2838 = load float, float addrspace(3)* %2837, align 4, !tbaa !5
  %2839 = fmul contract float %2836, %2838
  %2840 = fsub contract float %2835, %2839
  store float %2840, float addrspace(3)* %2719, align 4, !tbaa !5
  %2841 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 24), align 16, !tbaa !5
  %2842 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %2843 = load float, float addrspace(3)* %2842, align 4, !tbaa !5
  %2844 = fmul contract float %2841, %2843
  %2845 = fsub contract float %2840, %2844
  store float %2845, float addrspace(3)* %2719, align 4, !tbaa !5
  %2846 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 25), align 4, !tbaa !5
  %2847 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %2848 = load float, float addrspace(3)* %2847, align 4, !tbaa !5
  %2849 = fmul contract float %2846, %2848
  %2850 = fsub contract float %2845, %2849
  store float %2850, float addrspace(3)* %2719, align 4, !tbaa !5
  %2851 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 26), align 8, !tbaa !5
  %2852 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %2853 = load float, float addrspace(3)* %2852, align 4, !tbaa !5
  %2854 = fmul contract float %2851, %2853
  %2855 = fsub contract float %2850, %2854
  store float %2855, float addrspace(3)* %2719, align 4, !tbaa !5
  %2856 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 27), align 4, !tbaa !5
  %2857 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 27, i32 %4
  %2858 = load float, float addrspace(3)* %2857, align 4, !tbaa !5
  %2859 = fmul contract float %2856, %2858
  %2860 = fsub contract float %2855, %2859
  store float %2860, float addrspace(3)* %2719, align 4, !tbaa !5
  %2861 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 29, i32 %4
  %2862 = load float, float addrspace(3)* %2861, align 4, !tbaa !5
  %2863 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 0), align 16, !tbaa !5
  %2864 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %2865 = load float, float addrspace(3)* %2864, align 4, !tbaa !5
  %2866 = fmul contract float %2863, %2865
  %2867 = fsub contract float %2862, %2866
  store float %2867, float addrspace(3)* %2861, align 4, !tbaa !5
  %2868 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 1), align 4, !tbaa !5
  %2869 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %2870 = load float, float addrspace(3)* %2869, align 4, !tbaa !5
  %2871 = fmul contract float %2868, %2870
  %2872 = fsub contract float %2867, %2871
  store float %2872, float addrspace(3)* %2861, align 4, !tbaa !5
  %2873 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 2), align 8, !tbaa !5
  %2874 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %2875 = load float, float addrspace(3)* %2874, align 4, !tbaa !5
  %2876 = fmul contract float %2873, %2875
  %2877 = fsub contract float %2872, %2876
  store float %2877, float addrspace(3)* %2861, align 4, !tbaa !5
  %2878 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 3), align 4, !tbaa !5
  %2879 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %2880 = load float, float addrspace(3)* %2879, align 4, !tbaa !5
  %2881 = fmul contract float %2878, %2880
  %2882 = fsub contract float %2877, %2881
  store float %2882, float addrspace(3)* %2861, align 4, !tbaa !5
  %2883 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 4), align 16, !tbaa !5
  %2884 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %2885 = load float, float addrspace(3)* %2884, align 4, !tbaa !5
  %2886 = fmul contract float %2883, %2885
  %2887 = fsub contract float %2882, %2886
  store float %2887, float addrspace(3)* %2861, align 4, !tbaa !5
  %2888 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 5), align 4, !tbaa !5
  %2889 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %2890 = load float, float addrspace(3)* %2889, align 4, !tbaa !5
  %2891 = fmul contract float %2888, %2890
  %2892 = fsub contract float %2887, %2891
  store float %2892, float addrspace(3)* %2861, align 4, !tbaa !5
  %2893 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 6), align 8, !tbaa !5
  %2894 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %2895 = load float, float addrspace(3)* %2894, align 4, !tbaa !5
  %2896 = fmul contract float %2893, %2895
  %2897 = fsub contract float %2892, %2896
  store float %2897, float addrspace(3)* %2861, align 4, !tbaa !5
  %2898 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 7), align 4, !tbaa !5
  %2899 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %2900 = load float, float addrspace(3)* %2899, align 4, !tbaa !5
  %2901 = fmul contract float %2898, %2900
  %2902 = fsub contract float %2897, %2901
  store float %2902, float addrspace(3)* %2861, align 4, !tbaa !5
  %2903 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 8), align 16, !tbaa !5
  %2904 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %2905 = load float, float addrspace(3)* %2904, align 4, !tbaa !5
  %2906 = fmul contract float %2903, %2905
  %2907 = fsub contract float %2902, %2906
  store float %2907, float addrspace(3)* %2861, align 4, !tbaa !5
  %2908 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 9), align 4, !tbaa !5
  %2909 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %2910 = load float, float addrspace(3)* %2909, align 4, !tbaa !5
  %2911 = fmul contract float %2908, %2910
  %2912 = fsub contract float %2907, %2911
  store float %2912, float addrspace(3)* %2861, align 4, !tbaa !5
  %2913 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 10), align 8, !tbaa !5
  %2914 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %2915 = load float, float addrspace(3)* %2914, align 4, !tbaa !5
  %2916 = fmul contract float %2913, %2915
  %2917 = fsub contract float %2912, %2916
  store float %2917, float addrspace(3)* %2861, align 4, !tbaa !5
  %2918 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 11), align 4, !tbaa !5
  %2919 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %2920 = load float, float addrspace(3)* %2919, align 4, !tbaa !5
  %2921 = fmul contract float %2918, %2920
  %2922 = fsub contract float %2917, %2921
  store float %2922, float addrspace(3)* %2861, align 4, !tbaa !5
  %2923 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 12), align 16, !tbaa !5
  %2924 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %2925 = load float, float addrspace(3)* %2924, align 4, !tbaa !5
  %2926 = fmul contract float %2923, %2925
  %2927 = fsub contract float %2922, %2926
  store float %2927, float addrspace(3)* %2861, align 4, !tbaa !5
  %2928 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 13), align 4, !tbaa !5
  %2929 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %2930 = load float, float addrspace(3)* %2929, align 4, !tbaa !5
  %2931 = fmul contract float %2928, %2930
  %2932 = fsub contract float %2927, %2931
  store float %2932, float addrspace(3)* %2861, align 4, !tbaa !5
  %2933 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 14), align 8, !tbaa !5
  %2934 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %2935 = load float, float addrspace(3)* %2934, align 4, !tbaa !5
  %2936 = fmul contract float %2933, %2935
  %2937 = fsub contract float %2932, %2936
  store float %2937, float addrspace(3)* %2861, align 4, !tbaa !5
  %2938 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 15), align 4, !tbaa !5
  %2939 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %2940 = load float, float addrspace(3)* %2939, align 4, !tbaa !5
  %2941 = fmul contract float %2938, %2940
  %2942 = fsub contract float %2937, %2941
  store float %2942, float addrspace(3)* %2861, align 4, !tbaa !5
  %2943 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 16), align 16, !tbaa !5
  %2944 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %2945 = load float, float addrspace(3)* %2944, align 4, !tbaa !5
  %2946 = fmul contract float %2943, %2945
  %2947 = fsub contract float %2942, %2946
  store float %2947, float addrspace(3)* %2861, align 4, !tbaa !5
  %2948 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 17), align 4, !tbaa !5
  %2949 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %2950 = load float, float addrspace(3)* %2949, align 4, !tbaa !5
  %2951 = fmul contract float %2948, %2950
  %2952 = fsub contract float %2947, %2951
  store float %2952, float addrspace(3)* %2861, align 4, !tbaa !5
  %2953 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 18), align 8, !tbaa !5
  %2954 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %2955 = load float, float addrspace(3)* %2954, align 4, !tbaa !5
  %2956 = fmul contract float %2953, %2955
  %2957 = fsub contract float %2952, %2956
  store float %2957, float addrspace(3)* %2861, align 4, !tbaa !5
  %2958 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 19), align 4, !tbaa !5
  %2959 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %2960 = load float, float addrspace(3)* %2959, align 4, !tbaa !5
  %2961 = fmul contract float %2958, %2960
  %2962 = fsub contract float %2957, %2961
  store float %2962, float addrspace(3)* %2861, align 4, !tbaa !5
  %2963 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 20), align 16, !tbaa !5
  %2964 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %2965 = load float, float addrspace(3)* %2964, align 4, !tbaa !5
  %2966 = fmul contract float %2963, %2965
  %2967 = fsub contract float %2962, %2966
  store float %2967, float addrspace(3)* %2861, align 4, !tbaa !5
  %2968 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 21), align 4, !tbaa !5
  %2969 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %2970 = load float, float addrspace(3)* %2969, align 4, !tbaa !5
  %2971 = fmul contract float %2968, %2970
  %2972 = fsub contract float %2967, %2971
  store float %2972, float addrspace(3)* %2861, align 4, !tbaa !5
  %2973 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 22), align 8, !tbaa !5
  %2974 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %2975 = load float, float addrspace(3)* %2974, align 4, !tbaa !5
  %2976 = fmul contract float %2973, %2975
  %2977 = fsub contract float %2972, %2976
  store float %2977, float addrspace(3)* %2861, align 4, !tbaa !5
  %2978 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 23), align 4, !tbaa !5
  %2979 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %2980 = load float, float addrspace(3)* %2979, align 4, !tbaa !5
  %2981 = fmul contract float %2978, %2980
  %2982 = fsub contract float %2977, %2981
  store float %2982, float addrspace(3)* %2861, align 4, !tbaa !5
  %2983 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 24), align 16, !tbaa !5
  %2984 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %2985 = load float, float addrspace(3)* %2984, align 4, !tbaa !5
  %2986 = fmul contract float %2983, %2985
  %2987 = fsub contract float %2982, %2986
  store float %2987, float addrspace(3)* %2861, align 4, !tbaa !5
  %2988 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 25), align 4, !tbaa !5
  %2989 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %2990 = load float, float addrspace(3)* %2989, align 4, !tbaa !5
  %2991 = fmul contract float %2988, %2990
  %2992 = fsub contract float %2987, %2991
  store float %2992, float addrspace(3)* %2861, align 4, !tbaa !5
  %2993 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 26), align 8, !tbaa !5
  %2994 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %2995 = load float, float addrspace(3)* %2994, align 4, !tbaa !5
  %2996 = fmul contract float %2993, %2995
  %2997 = fsub contract float %2992, %2996
  store float %2997, float addrspace(3)* %2861, align 4, !tbaa !5
  %2998 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 27), align 4, !tbaa !5
  %2999 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 27, i32 %4
  %3000 = load float, float addrspace(3)* %2999, align 4, !tbaa !5
  %3001 = fmul contract float %2998, %3000
  %3002 = fsub contract float %2997, %3001
  store float %3002, float addrspace(3)* %2861, align 4, !tbaa !5
  %3003 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 28), align 16, !tbaa !5
  %3004 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 28, i32 %4
  %3005 = load float, float addrspace(3)* %3004, align 4, !tbaa !5
  %3006 = fmul contract float %3003, %3005
  %3007 = fsub contract float %3002, %3006
  store float %3007, float addrspace(3)* %2861, align 4, !tbaa !5
  %3008 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 30, i32 %4
  %3009 = load float, float addrspace(3)* %3008, align 4, !tbaa !5
  %3010 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 0), align 16, !tbaa !5
  %3011 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %3012 = load float, float addrspace(3)* %3011, align 4, !tbaa !5
  %3013 = fmul contract float %3010, %3012
  %3014 = fsub contract float %3009, %3013
  store float %3014, float addrspace(3)* %3008, align 4, !tbaa !5
  %3015 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 1), align 4, !tbaa !5
  %3016 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %3017 = load float, float addrspace(3)* %3016, align 4, !tbaa !5
  %3018 = fmul contract float %3015, %3017
  %3019 = fsub contract float %3014, %3018
  store float %3019, float addrspace(3)* %3008, align 4, !tbaa !5
  %3020 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 2), align 8, !tbaa !5
  %3021 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %3022 = load float, float addrspace(3)* %3021, align 4, !tbaa !5
  %3023 = fmul contract float %3020, %3022
  %3024 = fsub contract float %3019, %3023
  store float %3024, float addrspace(3)* %3008, align 4, !tbaa !5
  %3025 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 3), align 4, !tbaa !5
  %3026 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %3027 = load float, float addrspace(3)* %3026, align 4, !tbaa !5
  %3028 = fmul contract float %3025, %3027
  %3029 = fsub contract float %3024, %3028
  store float %3029, float addrspace(3)* %3008, align 4, !tbaa !5
  %3030 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 4), align 16, !tbaa !5
  %3031 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %3032 = load float, float addrspace(3)* %3031, align 4, !tbaa !5
  %3033 = fmul contract float %3030, %3032
  %3034 = fsub contract float %3029, %3033
  store float %3034, float addrspace(3)* %3008, align 4, !tbaa !5
  %3035 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 5), align 4, !tbaa !5
  %3036 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %3037 = load float, float addrspace(3)* %3036, align 4, !tbaa !5
  %3038 = fmul contract float %3035, %3037
  %3039 = fsub contract float %3034, %3038
  store float %3039, float addrspace(3)* %3008, align 4, !tbaa !5
  %3040 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 6), align 8, !tbaa !5
  %3041 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %3042 = load float, float addrspace(3)* %3041, align 4, !tbaa !5
  %3043 = fmul contract float %3040, %3042
  %3044 = fsub contract float %3039, %3043
  store float %3044, float addrspace(3)* %3008, align 4, !tbaa !5
  %3045 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 7), align 4, !tbaa !5
  %3046 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %3047 = load float, float addrspace(3)* %3046, align 4, !tbaa !5
  %3048 = fmul contract float %3045, %3047
  %3049 = fsub contract float %3044, %3048
  store float %3049, float addrspace(3)* %3008, align 4, !tbaa !5
  %3050 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 8), align 16, !tbaa !5
  %3051 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %3052 = load float, float addrspace(3)* %3051, align 4, !tbaa !5
  %3053 = fmul contract float %3050, %3052
  %3054 = fsub contract float %3049, %3053
  store float %3054, float addrspace(3)* %3008, align 4, !tbaa !5
  %3055 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 9), align 4, !tbaa !5
  %3056 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %3057 = load float, float addrspace(3)* %3056, align 4, !tbaa !5
  %3058 = fmul contract float %3055, %3057
  %3059 = fsub contract float %3054, %3058
  store float %3059, float addrspace(3)* %3008, align 4, !tbaa !5
  %3060 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 10), align 8, !tbaa !5
  %3061 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %3062 = load float, float addrspace(3)* %3061, align 4, !tbaa !5
  %3063 = fmul contract float %3060, %3062
  %3064 = fsub contract float %3059, %3063
  store float %3064, float addrspace(3)* %3008, align 4, !tbaa !5
  %3065 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 11), align 4, !tbaa !5
  %3066 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %3067 = load float, float addrspace(3)* %3066, align 4, !tbaa !5
  %3068 = fmul contract float %3065, %3067
  %3069 = fsub contract float %3064, %3068
  store float %3069, float addrspace(3)* %3008, align 4, !tbaa !5
  %3070 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 12), align 16, !tbaa !5
  %3071 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %3072 = load float, float addrspace(3)* %3071, align 4, !tbaa !5
  %3073 = fmul contract float %3070, %3072
  %3074 = fsub contract float %3069, %3073
  store float %3074, float addrspace(3)* %3008, align 4, !tbaa !5
  %3075 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 13), align 4, !tbaa !5
  %3076 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %3077 = load float, float addrspace(3)* %3076, align 4, !tbaa !5
  %3078 = fmul contract float %3075, %3077
  %3079 = fsub contract float %3074, %3078
  store float %3079, float addrspace(3)* %3008, align 4, !tbaa !5
  %3080 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 14), align 8, !tbaa !5
  %3081 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %3082 = load float, float addrspace(3)* %3081, align 4, !tbaa !5
  %3083 = fmul contract float %3080, %3082
  %3084 = fsub contract float %3079, %3083
  store float %3084, float addrspace(3)* %3008, align 4, !tbaa !5
  %3085 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 15), align 4, !tbaa !5
  %3086 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %3087 = load float, float addrspace(3)* %3086, align 4, !tbaa !5
  %3088 = fmul contract float %3085, %3087
  %3089 = fsub contract float %3084, %3088
  store float %3089, float addrspace(3)* %3008, align 4, !tbaa !5
  %3090 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 16), align 16, !tbaa !5
  %3091 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %3092 = load float, float addrspace(3)* %3091, align 4, !tbaa !5
  %3093 = fmul contract float %3090, %3092
  %3094 = fsub contract float %3089, %3093
  store float %3094, float addrspace(3)* %3008, align 4, !tbaa !5
  %3095 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 17), align 4, !tbaa !5
  %3096 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %3097 = load float, float addrspace(3)* %3096, align 4, !tbaa !5
  %3098 = fmul contract float %3095, %3097
  %3099 = fsub contract float %3094, %3098
  store float %3099, float addrspace(3)* %3008, align 4, !tbaa !5
  %3100 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 18), align 8, !tbaa !5
  %3101 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %3102 = load float, float addrspace(3)* %3101, align 4, !tbaa !5
  %3103 = fmul contract float %3100, %3102
  %3104 = fsub contract float %3099, %3103
  store float %3104, float addrspace(3)* %3008, align 4, !tbaa !5
  %3105 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 19), align 4, !tbaa !5
  %3106 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %3107 = load float, float addrspace(3)* %3106, align 4, !tbaa !5
  %3108 = fmul contract float %3105, %3107
  %3109 = fsub contract float %3104, %3108
  store float %3109, float addrspace(3)* %3008, align 4, !tbaa !5
  %3110 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 20), align 16, !tbaa !5
  %3111 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %3112 = load float, float addrspace(3)* %3111, align 4, !tbaa !5
  %3113 = fmul contract float %3110, %3112
  %3114 = fsub contract float %3109, %3113
  store float %3114, float addrspace(3)* %3008, align 4, !tbaa !5
  %3115 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 21), align 4, !tbaa !5
  %3116 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %3117 = load float, float addrspace(3)* %3116, align 4, !tbaa !5
  %3118 = fmul contract float %3115, %3117
  %3119 = fsub contract float %3114, %3118
  store float %3119, float addrspace(3)* %3008, align 4, !tbaa !5
  %3120 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 22), align 8, !tbaa !5
  %3121 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %3122 = load float, float addrspace(3)* %3121, align 4, !tbaa !5
  %3123 = fmul contract float %3120, %3122
  %3124 = fsub contract float %3119, %3123
  store float %3124, float addrspace(3)* %3008, align 4, !tbaa !5
  %3125 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 23), align 4, !tbaa !5
  %3126 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %3127 = load float, float addrspace(3)* %3126, align 4, !tbaa !5
  %3128 = fmul contract float %3125, %3127
  %3129 = fsub contract float %3124, %3128
  store float %3129, float addrspace(3)* %3008, align 4, !tbaa !5
  %3130 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 24), align 16, !tbaa !5
  %3131 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %3132 = load float, float addrspace(3)* %3131, align 4, !tbaa !5
  %3133 = fmul contract float %3130, %3132
  %3134 = fsub contract float %3129, %3133
  store float %3134, float addrspace(3)* %3008, align 4, !tbaa !5
  %3135 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 25), align 4, !tbaa !5
  %3136 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %3137 = load float, float addrspace(3)* %3136, align 4, !tbaa !5
  %3138 = fmul contract float %3135, %3137
  %3139 = fsub contract float %3134, %3138
  store float %3139, float addrspace(3)* %3008, align 4, !tbaa !5
  %3140 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 26), align 8, !tbaa !5
  %3141 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %3142 = load float, float addrspace(3)* %3141, align 4, !tbaa !5
  %3143 = fmul contract float %3140, %3142
  %3144 = fsub contract float %3139, %3143
  store float %3144, float addrspace(3)* %3008, align 4, !tbaa !5
  %3145 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 27), align 4, !tbaa !5
  %3146 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 27, i32 %4
  %3147 = load float, float addrspace(3)* %3146, align 4, !tbaa !5
  %3148 = fmul contract float %3145, %3147
  %3149 = fsub contract float %3144, %3148
  store float %3149, float addrspace(3)* %3008, align 4, !tbaa !5
  %3150 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 28), align 16, !tbaa !5
  %3151 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 28, i32 %4
  %3152 = load float, float addrspace(3)* %3151, align 4, !tbaa !5
  %3153 = fmul contract float %3150, %3152
  %3154 = fsub contract float %3149, %3153
  store float %3154, float addrspace(3)* %3008, align 4, !tbaa !5
  %3155 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 29), align 4, !tbaa !5
  %3156 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 29, i32 %4
  %3157 = load float, float addrspace(3)* %3156, align 4, !tbaa !5
  %3158 = fmul contract float %3155, %3157
  %3159 = fsub contract float %3154, %3158
  store float %3159, float addrspace(3)* %3008, align 4, !tbaa !5
  %3160 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 31, i32 %4
  %3161 = load float, float addrspace(3)* %3160, align 4, !tbaa !5
  %3162 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 0), align 16, !tbaa !5
  %3163 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 0, i32 %4
  %3164 = load float, float addrspace(3)* %3163, align 4, !tbaa !5
  %3165 = fmul contract float %3162, %3164
  %3166 = fsub contract float %3161, %3165
  store float %3166, float addrspace(3)* %3160, align 4, !tbaa !5
  %3167 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 1), align 4, !tbaa !5
  %3168 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %3169 = load float, float addrspace(3)* %3168, align 4, !tbaa !5
  %3170 = fmul contract float %3167, %3169
  %3171 = fsub contract float %3166, %3170
  store float %3171, float addrspace(3)* %3160, align 4, !tbaa !5
  %3172 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 2), align 8, !tbaa !5
  %3173 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %3174 = load float, float addrspace(3)* %3173, align 4, !tbaa !5
  %3175 = fmul contract float %3172, %3174
  %3176 = fsub contract float %3171, %3175
  store float %3176, float addrspace(3)* %3160, align 4, !tbaa !5
  %3177 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 3), align 4, !tbaa !5
  %3178 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %3179 = load float, float addrspace(3)* %3178, align 4, !tbaa !5
  %3180 = fmul contract float %3177, %3179
  %3181 = fsub contract float %3176, %3180
  store float %3181, float addrspace(3)* %3160, align 4, !tbaa !5
  %3182 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 4), align 16, !tbaa !5
  %3183 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %3184 = load float, float addrspace(3)* %3183, align 4, !tbaa !5
  %3185 = fmul contract float %3182, %3184
  %3186 = fsub contract float %3181, %3185
  store float %3186, float addrspace(3)* %3160, align 4, !tbaa !5
  %3187 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 5), align 4, !tbaa !5
  %3188 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %3189 = load float, float addrspace(3)* %3188, align 4, !tbaa !5
  %3190 = fmul contract float %3187, %3189
  %3191 = fsub contract float %3186, %3190
  store float %3191, float addrspace(3)* %3160, align 4, !tbaa !5
  %3192 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 6), align 8, !tbaa !5
  %3193 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %3194 = load float, float addrspace(3)* %3193, align 4, !tbaa !5
  %3195 = fmul contract float %3192, %3194
  %3196 = fsub contract float %3191, %3195
  store float %3196, float addrspace(3)* %3160, align 4, !tbaa !5
  %3197 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 7), align 4, !tbaa !5
  %3198 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %3199 = load float, float addrspace(3)* %3198, align 4, !tbaa !5
  %3200 = fmul contract float %3197, %3199
  %3201 = fsub contract float %3196, %3200
  store float %3201, float addrspace(3)* %3160, align 4, !tbaa !5
  %3202 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 8), align 16, !tbaa !5
  %3203 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %3204 = load float, float addrspace(3)* %3203, align 4, !tbaa !5
  %3205 = fmul contract float %3202, %3204
  %3206 = fsub contract float %3201, %3205
  store float %3206, float addrspace(3)* %3160, align 4, !tbaa !5
  %3207 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 9), align 4, !tbaa !5
  %3208 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %3209 = load float, float addrspace(3)* %3208, align 4, !tbaa !5
  %3210 = fmul contract float %3207, %3209
  %3211 = fsub contract float %3206, %3210
  store float %3211, float addrspace(3)* %3160, align 4, !tbaa !5
  %3212 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 10), align 8, !tbaa !5
  %3213 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %3214 = load float, float addrspace(3)* %3213, align 4, !tbaa !5
  %3215 = fmul contract float %3212, %3214
  %3216 = fsub contract float %3211, %3215
  store float %3216, float addrspace(3)* %3160, align 4, !tbaa !5
  %3217 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 11), align 4, !tbaa !5
  %3218 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %3219 = load float, float addrspace(3)* %3218, align 4, !tbaa !5
  %3220 = fmul contract float %3217, %3219
  %3221 = fsub contract float %3216, %3220
  store float %3221, float addrspace(3)* %3160, align 4, !tbaa !5
  %3222 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 12), align 16, !tbaa !5
  %3223 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %3224 = load float, float addrspace(3)* %3223, align 4, !tbaa !5
  %3225 = fmul contract float %3222, %3224
  %3226 = fsub contract float %3221, %3225
  store float %3226, float addrspace(3)* %3160, align 4, !tbaa !5
  %3227 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 13), align 4, !tbaa !5
  %3228 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %3229 = load float, float addrspace(3)* %3228, align 4, !tbaa !5
  %3230 = fmul contract float %3227, %3229
  %3231 = fsub contract float %3226, %3230
  store float %3231, float addrspace(3)* %3160, align 4, !tbaa !5
  %3232 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 14), align 8, !tbaa !5
  %3233 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %3234 = load float, float addrspace(3)* %3233, align 4, !tbaa !5
  %3235 = fmul contract float %3232, %3234
  %3236 = fsub contract float %3231, %3235
  store float %3236, float addrspace(3)* %3160, align 4, !tbaa !5
  %3237 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 15), align 4, !tbaa !5
  %3238 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %3239 = load float, float addrspace(3)* %3238, align 4, !tbaa !5
  %3240 = fmul contract float %3237, %3239
  %3241 = fsub contract float %3236, %3240
  store float %3241, float addrspace(3)* %3160, align 4, !tbaa !5
  %3242 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 16), align 16, !tbaa !5
  %3243 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %3244 = load float, float addrspace(3)* %3243, align 4, !tbaa !5
  %3245 = fmul contract float %3242, %3244
  %3246 = fsub contract float %3241, %3245
  store float %3246, float addrspace(3)* %3160, align 4, !tbaa !5
  %3247 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 17), align 4, !tbaa !5
  %3248 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %3249 = load float, float addrspace(3)* %3248, align 4, !tbaa !5
  %3250 = fmul contract float %3247, %3249
  %3251 = fsub contract float %3246, %3250
  store float %3251, float addrspace(3)* %3160, align 4, !tbaa !5
  %3252 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 18), align 8, !tbaa !5
  %3253 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %3254 = load float, float addrspace(3)* %3253, align 4, !tbaa !5
  %3255 = fmul contract float %3252, %3254
  %3256 = fsub contract float %3251, %3255
  store float %3256, float addrspace(3)* %3160, align 4, !tbaa !5
  %3257 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 19), align 4, !tbaa !5
  %3258 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %3259 = load float, float addrspace(3)* %3258, align 4, !tbaa !5
  %3260 = fmul contract float %3257, %3259
  %3261 = fsub contract float %3256, %3260
  store float %3261, float addrspace(3)* %3160, align 4, !tbaa !5
  %3262 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 20), align 16, !tbaa !5
  %3263 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %3264 = load float, float addrspace(3)* %3263, align 4, !tbaa !5
  %3265 = fmul contract float %3262, %3264
  %3266 = fsub contract float %3261, %3265
  store float %3266, float addrspace(3)* %3160, align 4, !tbaa !5
  %3267 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 21), align 4, !tbaa !5
  %3268 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %3269 = load float, float addrspace(3)* %3268, align 4, !tbaa !5
  %3270 = fmul contract float %3267, %3269
  %3271 = fsub contract float %3266, %3270
  store float %3271, float addrspace(3)* %3160, align 4, !tbaa !5
  %3272 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 22), align 8, !tbaa !5
  %3273 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %3274 = load float, float addrspace(3)* %3273, align 4, !tbaa !5
  %3275 = fmul contract float %3272, %3274
  %3276 = fsub contract float %3271, %3275
  store float %3276, float addrspace(3)* %3160, align 4, !tbaa !5
  %3277 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 23), align 4, !tbaa !5
  %3278 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %3279 = load float, float addrspace(3)* %3278, align 4, !tbaa !5
  %3280 = fmul contract float %3277, %3279
  %3281 = fsub contract float %3276, %3280
  store float %3281, float addrspace(3)* %3160, align 4, !tbaa !5
  %3282 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 24), align 16, !tbaa !5
  %3283 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %3284 = load float, float addrspace(3)* %3283, align 4, !tbaa !5
  %3285 = fmul contract float %3282, %3284
  %3286 = fsub contract float %3281, %3285
  store float %3286, float addrspace(3)* %3160, align 4, !tbaa !5
  %3287 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 25), align 4, !tbaa !5
  %3288 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %3289 = load float, float addrspace(3)* %3288, align 4, !tbaa !5
  %3290 = fmul contract float %3287, %3289
  %3291 = fsub contract float %3286, %3290
  store float %3291, float addrspace(3)* %3160, align 4, !tbaa !5
  %3292 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 26), align 8, !tbaa !5
  %3293 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %3294 = load float, float addrspace(3)* %3293, align 4, !tbaa !5
  %3295 = fmul contract float %3292, %3294
  %3296 = fsub contract float %3291, %3295
  store float %3296, float addrspace(3)* %3160, align 4, !tbaa !5
  %3297 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 27), align 4, !tbaa !5
  %3298 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 27, i32 %4
  %3299 = load float, float addrspace(3)* %3298, align 4, !tbaa !5
  %3300 = fmul contract float %3297, %3299
  %3301 = fsub contract float %3296, %3300
  store float %3301, float addrspace(3)* %3160, align 4, !tbaa !5
  %3302 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 28), align 16, !tbaa !5
  %3303 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 28, i32 %4
  %3304 = load float, float addrspace(3)* %3303, align 4, !tbaa !5
  %3305 = fmul contract float %3302, %3304
  %3306 = fsub contract float %3301, %3305
  store float %3306, float addrspace(3)* %3160, align 4, !tbaa !5
  %3307 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 29), align 4, !tbaa !5
  %3308 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 29, i32 %4
  %3309 = load float, float addrspace(3)* %3308, align 4, !tbaa !5
  %3310 = fmul contract float %3307, %3309
  %3311 = fsub contract float %3306, %3310
  store float %3311, float addrspace(3)* %3160, align 4, !tbaa !5
  %3312 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 30), align 8, !tbaa !5
  %3313 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 30, i32 %4
  %3314 = load float, float addrspace(3)* %3313, align 4, !tbaa !5
  %3315 = fmul contract float %3312, %3314
  %3316 = fsub contract float %3311, %3315
  store float %3316, float addrspace(3)* %3160, align 4, !tbaa !5
  br label %5897

3317:                                             ; preds = %767
  %3318 = add nsw i32 %4, -32
  %3319 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 0
  %3320 = load float, float addrspace(3)* %3319, align 16, !tbaa !5
  %3321 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 0), align 16, !tbaa !5
  %3322 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 0
  %3323 = fdiv contract float %3320, %3321
  store float %3323, float addrspace(3)* %3322, align 16, !tbaa !5
  %3324 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3325 = load float, float addrspace(3)* %3324, align 4, !tbaa !5
  %3326 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 1), align 4, !tbaa !5
  %3327 = fmul contract float %3323, %3326
  %3328 = fsub contract float %3325, %3327
  store float %3328, float addrspace(3)* %3324, align 4, !tbaa !5
  %3329 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 1), align 4, !tbaa !5
  %3330 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3331 = fdiv contract float %3328, %3329
  store float %3331, float addrspace(3)* %3330, align 4, !tbaa !5
  %3332 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3333 = load float, float addrspace(3)* %3332, align 8, !tbaa !5
  %3334 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 2), align 8, !tbaa !5
  %3335 = fmul contract float %3323, %3334
  %3336 = fsub contract float %3333, %3335
  store float %3336, float addrspace(3)* %3332, align 8, !tbaa !5
  %3337 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3338 = load float, float addrspace(3)* %3337, align 4, !tbaa !5
  %3339 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 2), align 8, !tbaa !5
  %3340 = fmul contract float %3338, %3339
  %3341 = fsub contract float %3336, %3340
  store float %3341, float addrspace(3)* %3332, align 8, !tbaa !5
  %3342 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 2), align 8, !tbaa !5
  %3343 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3344 = fdiv contract float %3341, %3342
  store float %3344, float addrspace(3)* %3343, align 8, !tbaa !5
  %3345 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3346 = load float, float addrspace(3)* %3345, align 4, !tbaa !5
  %3347 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 3), align 4, !tbaa !5
  %3348 = fmul contract float %3323, %3347
  %3349 = fsub contract float %3346, %3348
  store float %3349, float addrspace(3)* %3345, align 4, !tbaa !5
  %3350 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3351 = load float, float addrspace(3)* %3350, align 4, !tbaa !5
  %3352 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 3), align 4, !tbaa !5
  %3353 = fmul contract float %3351, %3352
  %3354 = fsub contract float %3349, %3353
  store float %3354, float addrspace(3)* %3345, align 4, !tbaa !5
  %3355 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3356 = load float, float addrspace(3)* %3355, align 8, !tbaa !5
  %3357 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 3), align 4, !tbaa !5
  %3358 = fmul contract float %3356, %3357
  %3359 = fsub contract float %3354, %3358
  store float %3359, float addrspace(3)* %3345, align 4, !tbaa !5
  %3360 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 3), align 4, !tbaa !5
  %3361 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3362 = fdiv contract float %3359, %3360
  store float %3362, float addrspace(3)* %3361, align 4, !tbaa !5
  %3363 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3364 = load float, float addrspace(3)* %3363, align 16, !tbaa !5
  %3365 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 4), align 16, !tbaa !5
  %3366 = fmul contract float %3323, %3365
  %3367 = fsub contract float %3364, %3366
  store float %3367, float addrspace(3)* %3363, align 16, !tbaa !5
  %3368 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3369 = load float, float addrspace(3)* %3368, align 4, !tbaa !5
  %3370 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 4), align 16, !tbaa !5
  %3371 = fmul contract float %3369, %3370
  %3372 = fsub contract float %3367, %3371
  store float %3372, float addrspace(3)* %3363, align 16, !tbaa !5
  %3373 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3374 = load float, float addrspace(3)* %3373, align 8, !tbaa !5
  %3375 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 4), align 16, !tbaa !5
  %3376 = fmul contract float %3374, %3375
  %3377 = fsub contract float %3372, %3376
  store float %3377, float addrspace(3)* %3363, align 16, !tbaa !5
  %3378 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3379 = load float, float addrspace(3)* %3378, align 4, !tbaa !5
  %3380 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 4), align 16, !tbaa !5
  %3381 = fmul contract float %3379, %3380
  %3382 = fsub contract float %3377, %3381
  store float %3382, float addrspace(3)* %3363, align 16, !tbaa !5
  %3383 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 4), align 16, !tbaa !5
  %3384 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3385 = fdiv contract float %3382, %3383
  store float %3385, float addrspace(3)* %3384, align 16, !tbaa !5
  %3386 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3387 = load float, float addrspace(3)* %3386, align 4, !tbaa !5
  %3388 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 5), align 4, !tbaa !5
  %3389 = fmul contract float %3323, %3388
  %3390 = fsub contract float %3387, %3389
  store float %3390, float addrspace(3)* %3386, align 4, !tbaa !5
  %3391 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3392 = load float, float addrspace(3)* %3391, align 4, !tbaa !5
  %3393 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 5), align 4, !tbaa !5
  %3394 = fmul contract float %3392, %3393
  %3395 = fsub contract float %3390, %3394
  store float %3395, float addrspace(3)* %3386, align 4, !tbaa !5
  %3396 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3397 = load float, float addrspace(3)* %3396, align 8, !tbaa !5
  %3398 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 5), align 4, !tbaa !5
  %3399 = fmul contract float %3397, %3398
  %3400 = fsub contract float %3395, %3399
  store float %3400, float addrspace(3)* %3386, align 4, !tbaa !5
  %3401 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3402 = load float, float addrspace(3)* %3401, align 4, !tbaa !5
  %3403 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 5), align 4, !tbaa !5
  %3404 = fmul contract float %3402, %3403
  %3405 = fsub contract float %3400, %3404
  store float %3405, float addrspace(3)* %3386, align 4, !tbaa !5
  %3406 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3407 = load float, float addrspace(3)* %3406, align 16, !tbaa !5
  %3408 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 5), align 4, !tbaa !5
  %3409 = fmul contract float %3407, %3408
  %3410 = fsub contract float %3405, %3409
  store float %3410, float addrspace(3)* %3386, align 4, !tbaa !5
  %3411 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 5), align 4, !tbaa !5
  %3412 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3413 = fdiv contract float %3410, %3411
  store float %3413, float addrspace(3)* %3412, align 4, !tbaa !5
  %3414 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3415 = load float, float addrspace(3)* %3414, align 8, !tbaa !5
  %3416 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 6), align 8, !tbaa !5
  %3417 = fmul contract float %3323, %3416
  %3418 = fsub contract float %3415, %3417
  store float %3418, float addrspace(3)* %3414, align 8, !tbaa !5
  %3419 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3420 = load float, float addrspace(3)* %3419, align 4, !tbaa !5
  %3421 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 6), align 8, !tbaa !5
  %3422 = fmul contract float %3420, %3421
  %3423 = fsub contract float %3418, %3422
  store float %3423, float addrspace(3)* %3414, align 8, !tbaa !5
  %3424 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3425 = load float, float addrspace(3)* %3424, align 8, !tbaa !5
  %3426 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 6), align 8, !tbaa !5
  %3427 = fmul contract float %3425, %3426
  %3428 = fsub contract float %3423, %3427
  store float %3428, float addrspace(3)* %3414, align 8, !tbaa !5
  %3429 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3430 = load float, float addrspace(3)* %3429, align 4, !tbaa !5
  %3431 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 6), align 8, !tbaa !5
  %3432 = fmul contract float %3430, %3431
  %3433 = fsub contract float %3428, %3432
  store float %3433, float addrspace(3)* %3414, align 8, !tbaa !5
  %3434 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3435 = load float, float addrspace(3)* %3434, align 16, !tbaa !5
  %3436 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 6), align 8, !tbaa !5
  %3437 = fmul contract float %3435, %3436
  %3438 = fsub contract float %3433, %3437
  store float %3438, float addrspace(3)* %3414, align 8, !tbaa !5
  %3439 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3440 = load float, float addrspace(3)* %3439, align 4, !tbaa !5
  %3441 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 6), align 8, !tbaa !5
  %3442 = fmul contract float %3440, %3441
  %3443 = fsub contract float %3438, %3442
  store float %3443, float addrspace(3)* %3414, align 8, !tbaa !5
  %3444 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 6), align 8, !tbaa !5
  %3445 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3446 = fdiv contract float %3443, %3444
  store float %3446, float addrspace(3)* %3445, align 8, !tbaa !5
  %3447 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3448 = load float, float addrspace(3)* %3447, align 4, !tbaa !5
  %3449 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 7), align 4, !tbaa !5
  %3450 = fmul contract float %3323, %3449
  %3451 = fsub contract float %3448, %3450
  store float %3451, float addrspace(3)* %3447, align 4, !tbaa !5
  %3452 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3453 = load float, float addrspace(3)* %3452, align 4, !tbaa !5
  %3454 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 7), align 4, !tbaa !5
  %3455 = fmul contract float %3453, %3454
  %3456 = fsub contract float %3451, %3455
  store float %3456, float addrspace(3)* %3447, align 4, !tbaa !5
  %3457 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3458 = load float, float addrspace(3)* %3457, align 8, !tbaa !5
  %3459 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 7), align 4, !tbaa !5
  %3460 = fmul contract float %3458, %3459
  %3461 = fsub contract float %3456, %3460
  store float %3461, float addrspace(3)* %3447, align 4, !tbaa !5
  %3462 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3463 = load float, float addrspace(3)* %3462, align 4, !tbaa !5
  %3464 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 7), align 4, !tbaa !5
  %3465 = fmul contract float %3463, %3464
  %3466 = fsub contract float %3461, %3465
  store float %3466, float addrspace(3)* %3447, align 4, !tbaa !5
  %3467 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3468 = load float, float addrspace(3)* %3467, align 16, !tbaa !5
  %3469 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 7), align 4, !tbaa !5
  %3470 = fmul contract float %3468, %3469
  %3471 = fsub contract float %3466, %3470
  store float %3471, float addrspace(3)* %3447, align 4, !tbaa !5
  %3472 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3473 = load float, float addrspace(3)* %3472, align 4, !tbaa !5
  %3474 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 7), align 4, !tbaa !5
  %3475 = fmul contract float %3473, %3474
  %3476 = fsub contract float %3471, %3475
  store float %3476, float addrspace(3)* %3447, align 4, !tbaa !5
  %3477 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3478 = load float, float addrspace(3)* %3477, align 8, !tbaa !5
  %3479 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 7), align 4, !tbaa !5
  %3480 = fmul contract float %3478, %3479
  %3481 = fsub contract float %3476, %3480
  store float %3481, float addrspace(3)* %3447, align 4, !tbaa !5
  %3482 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 7), align 4, !tbaa !5
  %3483 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3484 = fdiv contract float %3481, %3482
  store float %3484, float addrspace(3)* %3483, align 4, !tbaa !5
  %3485 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3486 = load float, float addrspace(3)* %3485, align 16, !tbaa !5
  %3487 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 8), align 16, !tbaa !5
  %3488 = fmul contract float %3323, %3487
  %3489 = fsub contract float %3486, %3488
  store float %3489, float addrspace(3)* %3485, align 16, !tbaa !5
  %3490 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3491 = load float, float addrspace(3)* %3490, align 4, !tbaa !5
  %3492 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 8), align 16, !tbaa !5
  %3493 = fmul contract float %3491, %3492
  %3494 = fsub contract float %3489, %3493
  store float %3494, float addrspace(3)* %3485, align 16, !tbaa !5
  %3495 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3496 = load float, float addrspace(3)* %3495, align 8, !tbaa !5
  %3497 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 8), align 16, !tbaa !5
  %3498 = fmul contract float %3496, %3497
  %3499 = fsub contract float %3494, %3498
  store float %3499, float addrspace(3)* %3485, align 16, !tbaa !5
  %3500 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3501 = load float, float addrspace(3)* %3500, align 4, !tbaa !5
  %3502 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 8), align 16, !tbaa !5
  %3503 = fmul contract float %3501, %3502
  %3504 = fsub contract float %3499, %3503
  store float %3504, float addrspace(3)* %3485, align 16, !tbaa !5
  %3505 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3506 = load float, float addrspace(3)* %3505, align 16, !tbaa !5
  %3507 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 8), align 16, !tbaa !5
  %3508 = fmul contract float %3506, %3507
  %3509 = fsub contract float %3504, %3508
  store float %3509, float addrspace(3)* %3485, align 16, !tbaa !5
  %3510 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3511 = load float, float addrspace(3)* %3510, align 4, !tbaa !5
  %3512 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 8), align 16, !tbaa !5
  %3513 = fmul contract float %3511, %3512
  %3514 = fsub contract float %3509, %3513
  store float %3514, float addrspace(3)* %3485, align 16, !tbaa !5
  %3515 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3516 = load float, float addrspace(3)* %3515, align 8, !tbaa !5
  %3517 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 8), align 16, !tbaa !5
  %3518 = fmul contract float %3516, %3517
  %3519 = fsub contract float %3514, %3518
  store float %3519, float addrspace(3)* %3485, align 16, !tbaa !5
  %3520 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3521 = load float, float addrspace(3)* %3520, align 4, !tbaa !5
  %3522 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 8), align 16, !tbaa !5
  %3523 = fmul contract float %3521, %3522
  %3524 = fsub contract float %3519, %3523
  store float %3524, float addrspace(3)* %3485, align 16, !tbaa !5
  %3525 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 8), align 16, !tbaa !5
  %3526 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3527 = fdiv contract float %3524, %3525
  store float %3527, float addrspace(3)* %3526, align 16, !tbaa !5
  %3528 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3529 = load float, float addrspace(3)* %3528, align 4, !tbaa !5
  %3530 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 9), align 4, !tbaa !5
  %3531 = fmul contract float %3323, %3530
  %3532 = fsub contract float %3529, %3531
  store float %3532, float addrspace(3)* %3528, align 4, !tbaa !5
  %3533 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3534 = load float, float addrspace(3)* %3533, align 4, !tbaa !5
  %3535 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 9), align 4, !tbaa !5
  %3536 = fmul contract float %3534, %3535
  %3537 = fsub contract float %3532, %3536
  store float %3537, float addrspace(3)* %3528, align 4, !tbaa !5
  %3538 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3539 = load float, float addrspace(3)* %3538, align 8, !tbaa !5
  %3540 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 9), align 4, !tbaa !5
  %3541 = fmul contract float %3539, %3540
  %3542 = fsub contract float %3537, %3541
  store float %3542, float addrspace(3)* %3528, align 4, !tbaa !5
  %3543 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3544 = load float, float addrspace(3)* %3543, align 4, !tbaa !5
  %3545 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 9), align 4, !tbaa !5
  %3546 = fmul contract float %3544, %3545
  %3547 = fsub contract float %3542, %3546
  store float %3547, float addrspace(3)* %3528, align 4, !tbaa !5
  %3548 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3549 = load float, float addrspace(3)* %3548, align 16, !tbaa !5
  %3550 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 9), align 4, !tbaa !5
  %3551 = fmul contract float %3549, %3550
  %3552 = fsub contract float %3547, %3551
  store float %3552, float addrspace(3)* %3528, align 4, !tbaa !5
  %3553 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3554 = load float, float addrspace(3)* %3553, align 4, !tbaa !5
  %3555 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 9), align 4, !tbaa !5
  %3556 = fmul contract float %3554, %3555
  %3557 = fsub contract float %3552, %3556
  store float %3557, float addrspace(3)* %3528, align 4, !tbaa !5
  %3558 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3559 = load float, float addrspace(3)* %3558, align 8, !tbaa !5
  %3560 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 9), align 4, !tbaa !5
  %3561 = fmul contract float %3559, %3560
  %3562 = fsub contract float %3557, %3561
  store float %3562, float addrspace(3)* %3528, align 4, !tbaa !5
  %3563 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3564 = load float, float addrspace(3)* %3563, align 4, !tbaa !5
  %3565 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 9), align 4, !tbaa !5
  %3566 = fmul contract float %3564, %3565
  %3567 = fsub contract float %3562, %3566
  store float %3567, float addrspace(3)* %3528, align 4, !tbaa !5
  %3568 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3569 = load float, float addrspace(3)* %3568, align 16, !tbaa !5
  %3570 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 9), align 4, !tbaa !5
  %3571 = fmul contract float %3569, %3570
  %3572 = fsub contract float %3567, %3571
  store float %3572, float addrspace(3)* %3528, align 4, !tbaa !5
  %3573 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 9), align 4, !tbaa !5
  %3574 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3575 = fdiv contract float %3572, %3573
  store float %3575, float addrspace(3)* %3574, align 4, !tbaa !5
  %3576 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %3577 = load float, float addrspace(3)* %3576, align 8, !tbaa !5
  %3578 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 10), align 8, !tbaa !5
  %3579 = fmul contract float %3323, %3578
  %3580 = fsub contract float %3577, %3579
  store float %3580, float addrspace(3)* %3576, align 8, !tbaa !5
  %3581 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3582 = load float, float addrspace(3)* %3581, align 4, !tbaa !5
  %3583 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 10), align 8, !tbaa !5
  %3584 = fmul contract float %3582, %3583
  %3585 = fsub contract float %3580, %3584
  store float %3585, float addrspace(3)* %3576, align 8, !tbaa !5
  %3586 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3587 = load float, float addrspace(3)* %3586, align 8, !tbaa !5
  %3588 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 10), align 8, !tbaa !5
  %3589 = fmul contract float %3587, %3588
  %3590 = fsub contract float %3585, %3589
  store float %3590, float addrspace(3)* %3576, align 8, !tbaa !5
  %3591 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3592 = load float, float addrspace(3)* %3591, align 4, !tbaa !5
  %3593 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 10), align 8, !tbaa !5
  %3594 = fmul contract float %3592, %3593
  %3595 = fsub contract float %3590, %3594
  store float %3595, float addrspace(3)* %3576, align 8, !tbaa !5
  %3596 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3597 = load float, float addrspace(3)* %3596, align 16, !tbaa !5
  %3598 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 10), align 8, !tbaa !5
  %3599 = fmul contract float %3597, %3598
  %3600 = fsub contract float %3595, %3599
  store float %3600, float addrspace(3)* %3576, align 8, !tbaa !5
  %3601 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3602 = load float, float addrspace(3)* %3601, align 4, !tbaa !5
  %3603 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 10), align 8, !tbaa !5
  %3604 = fmul contract float %3602, %3603
  %3605 = fsub contract float %3600, %3604
  store float %3605, float addrspace(3)* %3576, align 8, !tbaa !5
  %3606 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3607 = load float, float addrspace(3)* %3606, align 8, !tbaa !5
  %3608 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 10), align 8, !tbaa !5
  %3609 = fmul contract float %3607, %3608
  %3610 = fsub contract float %3605, %3609
  store float %3610, float addrspace(3)* %3576, align 8, !tbaa !5
  %3611 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3612 = load float, float addrspace(3)* %3611, align 4, !tbaa !5
  %3613 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 10), align 8, !tbaa !5
  %3614 = fmul contract float %3612, %3613
  %3615 = fsub contract float %3610, %3614
  store float %3615, float addrspace(3)* %3576, align 8, !tbaa !5
  %3616 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3617 = load float, float addrspace(3)* %3616, align 16, !tbaa !5
  %3618 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 10), align 8, !tbaa !5
  %3619 = fmul contract float %3617, %3618
  %3620 = fsub contract float %3615, %3619
  store float %3620, float addrspace(3)* %3576, align 8, !tbaa !5
  %3621 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3622 = load float, float addrspace(3)* %3621, align 4, !tbaa !5
  %3623 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 10), align 8, !tbaa !5
  %3624 = fmul contract float %3622, %3623
  %3625 = fsub contract float %3620, %3624
  store float %3625, float addrspace(3)* %3576, align 8, !tbaa !5
  %3626 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 10), align 8, !tbaa !5
  %3627 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %3628 = fdiv contract float %3625, %3626
  store float %3628, float addrspace(3)* %3627, align 8, !tbaa !5
  %3629 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %3630 = load float, float addrspace(3)* %3629, align 4, !tbaa !5
  %3631 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 11), align 4, !tbaa !5
  %3632 = fmul contract float %3323, %3631
  %3633 = fsub contract float %3630, %3632
  store float %3633, float addrspace(3)* %3629, align 4, !tbaa !5
  %3634 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3635 = load float, float addrspace(3)* %3634, align 4, !tbaa !5
  %3636 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 11), align 4, !tbaa !5
  %3637 = fmul contract float %3635, %3636
  %3638 = fsub contract float %3633, %3637
  store float %3638, float addrspace(3)* %3629, align 4, !tbaa !5
  %3639 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3640 = load float, float addrspace(3)* %3639, align 8, !tbaa !5
  %3641 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 11), align 4, !tbaa !5
  %3642 = fmul contract float %3640, %3641
  %3643 = fsub contract float %3638, %3642
  store float %3643, float addrspace(3)* %3629, align 4, !tbaa !5
  %3644 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3645 = load float, float addrspace(3)* %3644, align 4, !tbaa !5
  %3646 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 11), align 4, !tbaa !5
  %3647 = fmul contract float %3645, %3646
  %3648 = fsub contract float %3643, %3647
  store float %3648, float addrspace(3)* %3629, align 4, !tbaa !5
  %3649 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3650 = load float, float addrspace(3)* %3649, align 16, !tbaa !5
  %3651 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 11), align 4, !tbaa !5
  %3652 = fmul contract float %3650, %3651
  %3653 = fsub contract float %3648, %3652
  store float %3653, float addrspace(3)* %3629, align 4, !tbaa !5
  %3654 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3655 = load float, float addrspace(3)* %3654, align 4, !tbaa !5
  %3656 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 11), align 4, !tbaa !5
  %3657 = fmul contract float %3655, %3656
  %3658 = fsub contract float %3653, %3657
  store float %3658, float addrspace(3)* %3629, align 4, !tbaa !5
  %3659 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3660 = load float, float addrspace(3)* %3659, align 8, !tbaa !5
  %3661 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 11), align 4, !tbaa !5
  %3662 = fmul contract float %3660, %3661
  %3663 = fsub contract float %3658, %3662
  store float %3663, float addrspace(3)* %3629, align 4, !tbaa !5
  %3664 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3665 = load float, float addrspace(3)* %3664, align 4, !tbaa !5
  %3666 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 11), align 4, !tbaa !5
  %3667 = fmul contract float %3665, %3666
  %3668 = fsub contract float %3663, %3667
  store float %3668, float addrspace(3)* %3629, align 4, !tbaa !5
  %3669 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3670 = load float, float addrspace(3)* %3669, align 16, !tbaa !5
  %3671 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 11), align 4, !tbaa !5
  %3672 = fmul contract float %3670, %3671
  %3673 = fsub contract float %3668, %3672
  store float %3673, float addrspace(3)* %3629, align 4, !tbaa !5
  %3674 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3675 = load float, float addrspace(3)* %3674, align 4, !tbaa !5
  %3676 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 11), align 4, !tbaa !5
  %3677 = fmul contract float %3675, %3676
  %3678 = fsub contract float %3673, %3677
  store float %3678, float addrspace(3)* %3629, align 4, !tbaa !5
  %3679 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %3680 = load float, float addrspace(3)* %3679, align 8, !tbaa !5
  %3681 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 11), align 4, !tbaa !5
  %3682 = fmul contract float %3680, %3681
  %3683 = fsub contract float %3678, %3682
  store float %3683, float addrspace(3)* %3629, align 4, !tbaa !5
  %3684 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 11), align 4, !tbaa !5
  %3685 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %3686 = fdiv contract float %3683, %3684
  store float %3686, float addrspace(3)* %3685, align 4, !tbaa !5
  %3687 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %3688 = load float, float addrspace(3)* %3687, align 16, !tbaa !5
  %3689 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 12), align 16, !tbaa !5
  %3690 = fmul contract float %3323, %3689
  %3691 = fsub contract float %3688, %3690
  store float %3691, float addrspace(3)* %3687, align 16, !tbaa !5
  %3692 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3693 = load float, float addrspace(3)* %3692, align 4, !tbaa !5
  %3694 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 12), align 16, !tbaa !5
  %3695 = fmul contract float %3693, %3694
  %3696 = fsub contract float %3691, %3695
  store float %3696, float addrspace(3)* %3687, align 16, !tbaa !5
  %3697 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3698 = load float, float addrspace(3)* %3697, align 8, !tbaa !5
  %3699 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 12), align 16, !tbaa !5
  %3700 = fmul contract float %3698, %3699
  %3701 = fsub contract float %3696, %3700
  store float %3701, float addrspace(3)* %3687, align 16, !tbaa !5
  %3702 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3703 = load float, float addrspace(3)* %3702, align 4, !tbaa !5
  %3704 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 12), align 16, !tbaa !5
  %3705 = fmul contract float %3703, %3704
  %3706 = fsub contract float %3701, %3705
  store float %3706, float addrspace(3)* %3687, align 16, !tbaa !5
  %3707 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3708 = load float, float addrspace(3)* %3707, align 16, !tbaa !5
  %3709 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 12), align 16, !tbaa !5
  %3710 = fmul contract float %3708, %3709
  %3711 = fsub contract float %3706, %3710
  store float %3711, float addrspace(3)* %3687, align 16, !tbaa !5
  %3712 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3713 = load float, float addrspace(3)* %3712, align 4, !tbaa !5
  %3714 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 12), align 16, !tbaa !5
  %3715 = fmul contract float %3713, %3714
  %3716 = fsub contract float %3711, %3715
  store float %3716, float addrspace(3)* %3687, align 16, !tbaa !5
  %3717 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3718 = load float, float addrspace(3)* %3717, align 8, !tbaa !5
  %3719 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 12), align 16, !tbaa !5
  %3720 = fmul contract float %3718, %3719
  %3721 = fsub contract float %3716, %3720
  store float %3721, float addrspace(3)* %3687, align 16, !tbaa !5
  %3722 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3723 = load float, float addrspace(3)* %3722, align 4, !tbaa !5
  %3724 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 12), align 16, !tbaa !5
  %3725 = fmul contract float %3723, %3724
  %3726 = fsub contract float %3721, %3725
  store float %3726, float addrspace(3)* %3687, align 16, !tbaa !5
  %3727 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3728 = load float, float addrspace(3)* %3727, align 16, !tbaa !5
  %3729 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 12), align 16, !tbaa !5
  %3730 = fmul contract float %3728, %3729
  %3731 = fsub contract float %3726, %3730
  store float %3731, float addrspace(3)* %3687, align 16, !tbaa !5
  %3732 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3733 = load float, float addrspace(3)* %3732, align 4, !tbaa !5
  %3734 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 12), align 16, !tbaa !5
  %3735 = fmul contract float %3733, %3734
  %3736 = fsub contract float %3731, %3735
  store float %3736, float addrspace(3)* %3687, align 16, !tbaa !5
  %3737 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %3738 = load float, float addrspace(3)* %3737, align 8, !tbaa !5
  %3739 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 12), align 16, !tbaa !5
  %3740 = fmul contract float %3738, %3739
  %3741 = fsub contract float %3736, %3740
  store float %3741, float addrspace(3)* %3687, align 16, !tbaa !5
  %3742 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %3743 = load float, float addrspace(3)* %3742, align 4, !tbaa !5
  %3744 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 12), align 16, !tbaa !5
  %3745 = fmul contract float %3743, %3744
  %3746 = fsub contract float %3741, %3745
  store float %3746, float addrspace(3)* %3687, align 16, !tbaa !5
  %3747 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 12), align 16, !tbaa !5
  %3748 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %3749 = fdiv contract float %3746, %3747
  store float %3749, float addrspace(3)* %3748, align 16, !tbaa !5
  %3750 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %3751 = load float, float addrspace(3)* %3750, align 4, !tbaa !5
  %3752 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 13), align 4, !tbaa !5
  %3753 = fmul contract float %3323, %3752
  %3754 = fsub contract float %3751, %3753
  store float %3754, float addrspace(3)* %3750, align 4, !tbaa !5
  %3755 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3756 = load float, float addrspace(3)* %3755, align 4, !tbaa !5
  %3757 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 13), align 4, !tbaa !5
  %3758 = fmul contract float %3756, %3757
  %3759 = fsub contract float %3754, %3758
  store float %3759, float addrspace(3)* %3750, align 4, !tbaa !5
  %3760 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3761 = load float, float addrspace(3)* %3760, align 8, !tbaa !5
  %3762 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 13), align 4, !tbaa !5
  %3763 = fmul contract float %3761, %3762
  %3764 = fsub contract float %3759, %3763
  store float %3764, float addrspace(3)* %3750, align 4, !tbaa !5
  %3765 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3766 = load float, float addrspace(3)* %3765, align 4, !tbaa !5
  %3767 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 13), align 4, !tbaa !5
  %3768 = fmul contract float %3766, %3767
  %3769 = fsub contract float %3764, %3768
  store float %3769, float addrspace(3)* %3750, align 4, !tbaa !5
  %3770 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3771 = load float, float addrspace(3)* %3770, align 16, !tbaa !5
  %3772 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 13), align 4, !tbaa !5
  %3773 = fmul contract float %3771, %3772
  %3774 = fsub contract float %3769, %3773
  store float %3774, float addrspace(3)* %3750, align 4, !tbaa !5
  %3775 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3776 = load float, float addrspace(3)* %3775, align 4, !tbaa !5
  %3777 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 13), align 4, !tbaa !5
  %3778 = fmul contract float %3776, %3777
  %3779 = fsub contract float %3774, %3778
  store float %3779, float addrspace(3)* %3750, align 4, !tbaa !5
  %3780 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3781 = load float, float addrspace(3)* %3780, align 8, !tbaa !5
  %3782 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 13), align 4, !tbaa !5
  %3783 = fmul contract float %3781, %3782
  %3784 = fsub contract float %3779, %3783
  store float %3784, float addrspace(3)* %3750, align 4, !tbaa !5
  %3785 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3786 = load float, float addrspace(3)* %3785, align 4, !tbaa !5
  %3787 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 13), align 4, !tbaa !5
  %3788 = fmul contract float %3786, %3787
  %3789 = fsub contract float %3784, %3788
  store float %3789, float addrspace(3)* %3750, align 4, !tbaa !5
  %3790 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3791 = load float, float addrspace(3)* %3790, align 16, !tbaa !5
  %3792 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 13), align 4, !tbaa !5
  %3793 = fmul contract float %3791, %3792
  %3794 = fsub contract float %3789, %3793
  store float %3794, float addrspace(3)* %3750, align 4, !tbaa !5
  %3795 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3796 = load float, float addrspace(3)* %3795, align 4, !tbaa !5
  %3797 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 13), align 4, !tbaa !5
  %3798 = fmul contract float %3796, %3797
  %3799 = fsub contract float %3794, %3798
  store float %3799, float addrspace(3)* %3750, align 4, !tbaa !5
  %3800 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %3801 = load float, float addrspace(3)* %3800, align 8, !tbaa !5
  %3802 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 13), align 4, !tbaa !5
  %3803 = fmul contract float %3801, %3802
  %3804 = fsub contract float %3799, %3803
  store float %3804, float addrspace(3)* %3750, align 4, !tbaa !5
  %3805 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %3806 = load float, float addrspace(3)* %3805, align 4, !tbaa !5
  %3807 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 13), align 4, !tbaa !5
  %3808 = fmul contract float %3806, %3807
  %3809 = fsub contract float %3804, %3808
  store float %3809, float addrspace(3)* %3750, align 4, !tbaa !5
  %3810 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %3811 = load float, float addrspace(3)* %3810, align 16, !tbaa !5
  %3812 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 13), align 4, !tbaa !5
  %3813 = fmul contract float %3811, %3812
  %3814 = fsub contract float %3809, %3813
  store float %3814, float addrspace(3)* %3750, align 4, !tbaa !5
  %3815 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 13), align 4, !tbaa !5
  %3816 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %3817 = fdiv contract float %3814, %3815
  store float %3817, float addrspace(3)* %3816, align 4, !tbaa !5
  %3818 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %3819 = load float, float addrspace(3)* %3818, align 8, !tbaa !5
  %3820 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 14), align 8, !tbaa !5
  %3821 = fmul contract float %3323, %3820
  %3822 = fsub contract float %3819, %3821
  store float %3822, float addrspace(3)* %3818, align 8, !tbaa !5
  %3823 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3824 = load float, float addrspace(3)* %3823, align 4, !tbaa !5
  %3825 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 14), align 8, !tbaa !5
  %3826 = fmul contract float %3824, %3825
  %3827 = fsub contract float %3822, %3826
  store float %3827, float addrspace(3)* %3818, align 8, !tbaa !5
  %3828 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3829 = load float, float addrspace(3)* %3828, align 8, !tbaa !5
  %3830 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 14), align 8, !tbaa !5
  %3831 = fmul contract float %3829, %3830
  %3832 = fsub contract float %3827, %3831
  store float %3832, float addrspace(3)* %3818, align 8, !tbaa !5
  %3833 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3834 = load float, float addrspace(3)* %3833, align 4, !tbaa !5
  %3835 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 14), align 8, !tbaa !5
  %3836 = fmul contract float %3834, %3835
  %3837 = fsub contract float %3832, %3836
  store float %3837, float addrspace(3)* %3818, align 8, !tbaa !5
  %3838 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3839 = load float, float addrspace(3)* %3838, align 16, !tbaa !5
  %3840 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 14), align 8, !tbaa !5
  %3841 = fmul contract float %3839, %3840
  %3842 = fsub contract float %3837, %3841
  store float %3842, float addrspace(3)* %3818, align 8, !tbaa !5
  %3843 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3844 = load float, float addrspace(3)* %3843, align 4, !tbaa !5
  %3845 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 14), align 8, !tbaa !5
  %3846 = fmul contract float %3844, %3845
  %3847 = fsub contract float %3842, %3846
  store float %3847, float addrspace(3)* %3818, align 8, !tbaa !5
  %3848 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3849 = load float, float addrspace(3)* %3848, align 8, !tbaa !5
  %3850 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 14), align 8, !tbaa !5
  %3851 = fmul contract float %3849, %3850
  %3852 = fsub contract float %3847, %3851
  store float %3852, float addrspace(3)* %3818, align 8, !tbaa !5
  %3853 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3854 = load float, float addrspace(3)* %3853, align 4, !tbaa !5
  %3855 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 14), align 8, !tbaa !5
  %3856 = fmul contract float %3854, %3855
  %3857 = fsub contract float %3852, %3856
  store float %3857, float addrspace(3)* %3818, align 8, !tbaa !5
  %3858 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3859 = load float, float addrspace(3)* %3858, align 16, !tbaa !5
  %3860 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 14), align 8, !tbaa !5
  %3861 = fmul contract float %3859, %3860
  %3862 = fsub contract float %3857, %3861
  store float %3862, float addrspace(3)* %3818, align 8, !tbaa !5
  %3863 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3864 = load float, float addrspace(3)* %3863, align 4, !tbaa !5
  %3865 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 14), align 8, !tbaa !5
  %3866 = fmul contract float %3864, %3865
  %3867 = fsub contract float %3862, %3866
  store float %3867, float addrspace(3)* %3818, align 8, !tbaa !5
  %3868 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %3869 = load float, float addrspace(3)* %3868, align 8, !tbaa !5
  %3870 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 14), align 8, !tbaa !5
  %3871 = fmul contract float %3869, %3870
  %3872 = fsub contract float %3867, %3871
  store float %3872, float addrspace(3)* %3818, align 8, !tbaa !5
  %3873 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %3874 = load float, float addrspace(3)* %3873, align 4, !tbaa !5
  %3875 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 14), align 8, !tbaa !5
  %3876 = fmul contract float %3874, %3875
  %3877 = fsub contract float %3872, %3876
  store float %3877, float addrspace(3)* %3818, align 8, !tbaa !5
  %3878 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %3879 = load float, float addrspace(3)* %3878, align 16, !tbaa !5
  %3880 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 14), align 8, !tbaa !5
  %3881 = fmul contract float %3879, %3880
  %3882 = fsub contract float %3877, %3881
  store float %3882, float addrspace(3)* %3818, align 8, !tbaa !5
  %3883 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %3884 = load float, float addrspace(3)* %3883, align 4, !tbaa !5
  %3885 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 14), align 8, !tbaa !5
  %3886 = fmul contract float %3884, %3885
  %3887 = fsub contract float %3882, %3886
  store float %3887, float addrspace(3)* %3818, align 8, !tbaa !5
  %3888 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 14), align 8, !tbaa !5
  %3889 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %3890 = fdiv contract float %3887, %3888
  store float %3890, float addrspace(3)* %3889, align 8, !tbaa !5
  %3891 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %3892 = load float, float addrspace(3)* %3891, align 4, !tbaa !5
  %3893 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 15), align 4, !tbaa !5
  %3894 = fmul contract float %3323, %3893
  %3895 = fsub contract float %3892, %3894
  store float %3895, float addrspace(3)* %3891, align 4, !tbaa !5
  %3896 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3897 = load float, float addrspace(3)* %3896, align 4, !tbaa !5
  %3898 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 15), align 4, !tbaa !5
  %3899 = fmul contract float %3897, %3898
  %3900 = fsub contract float %3895, %3899
  store float %3900, float addrspace(3)* %3891, align 4, !tbaa !5
  %3901 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3902 = load float, float addrspace(3)* %3901, align 8, !tbaa !5
  %3903 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 15), align 4, !tbaa !5
  %3904 = fmul contract float %3902, %3903
  %3905 = fsub contract float %3900, %3904
  store float %3905, float addrspace(3)* %3891, align 4, !tbaa !5
  %3906 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3907 = load float, float addrspace(3)* %3906, align 4, !tbaa !5
  %3908 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 15), align 4, !tbaa !5
  %3909 = fmul contract float %3907, %3908
  %3910 = fsub contract float %3905, %3909
  store float %3910, float addrspace(3)* %3891, align 4, !tbaa !5
  %3911 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3912 = load float, float addrspace(3)* %3911, align 16, !tbaa !5
  %3913 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 15), align 4, !tbaa !5
  %3914 = fmul contract float %3912, %3913
  %3915 = fsub contract float %3910, %3914
  store float %3915, float addrspace(3)* %3891, align 4, !tbaa !5
  %3916 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3917 = load float, float addrspace(3)* %3916, align 4, !tbaa !5
  %3918 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 15), align 4, !tbaa !5
  %3919 = fmul contract float %3917, %3918
  %3920 = fsub contract float %3915, %3919
  store float %3920, float addrspace(3)* %3891, align 4, !tbaa !5
  %3921 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %3922 = load float, float addrspace(3)* %3921, align 8, !tbaa !5
  %3923 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 15), align 4, !tbaa !5
  %3924 = fmul contract float %3922, %3923
  %3925 = fsub contract float %3920, %3924
  store float %3925, float addrspace(3)* %3891, align 4, !tbaa !5
  %3926 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %3927 = load float, float addrspace(3)* %3926, align 4, !tbaa !5
  %3928 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 15), align 4, !tbaa !5
  %3929 = fmul contract float %3927, %3928
  %3930 = fsub contract float %3925, %3929
  store float %3930, float addrspace(3)* %3891, align 4, !tbaa !5
  %3931 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %3932 = load float, float addrspace(3)* %3931, align 16, !tbaa !5
  %3933 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 15), align 4, !tbaa !5
  %3934 = fmul contract float %3932, %3933
  %3935 = fsub contract float %3930, %3934
  store float %3935, float addrspace(3)* %3891, align 4, !tbaa !5
  %3936 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %3937 = load float, float addrspace(3)* %3936, align 4, !tbaa !5
  %3938 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 15), align 4, !tbaa !5
  %3939 = fmul contract float %3937, %3938
  %3940 = fsub contract float %3935, %3939
  store float %3940, float addrspace(3)* %3891, align 4, !tbaa !5
  %3941 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %3942 = load float, float addrspace(3)* %3941, align 8, !tbaa !5
  %3943 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 15), align 4, !tbaa !5
  %3944 = fmul contract float %3942, %3943
  %3945 = fsub contract float %3940, %3944
  store float %3945, float addrspace(3)* %3891, align 4, !tbaa !5
  %3946 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %3947 = load float, float addrspace(3)* %3946, align 4, !tbaa !5
  %3948 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 15), align 4, !tbaa !5
  %3949 = fmul contract float %3947, %3948
  %3950 = fsub contract float %3945, %3949
  store float %3950, float addrspace(3)* %3891, align 4, !tbaa !5
  %3951 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %3952 = load float, float addrspace(3)* %3951, align 16, !tbaa !5
  %3953 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 15), align 4, !tbaa !5
  %3954 = fmul contract float %3952, %3953
  %3955 = fsub contract float %3950, %3954
  store float %3955, float addrspace(3)* %3891, align 4, !tbaa !5
  %3956 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %3957 = load float, float addrspace(3)* %3956, align 4, !tbaa !5
  %3958 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 15), align 4, !tbaa !5
  %3959 = fmul contract float %3957, %3958
  %3960 = fsub contract float %3955, %3959
  store float %3960, float addrspace(3)* %3891, align 4, !tbaa !5
  %3961 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %3962 = load float, float addrspace(3)* %3961, align 8, !tbaa !5
  %3963 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 15), align 4, !tbaa !5
  %3964 = fmul contract float %3962, %3963
  %3965 = fsub contract float %3960, %3964
  store float %3965, float addrspace(3)* %3891, align 4, !tbaa !5
  %3966 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 15), align 4, !tbaa !5
  %3967 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %3968 = fdiv contract float %3965, %3966
  store float %3968, float addrspace(3)* %3967, align 4, !tbaa !5
  %3969 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %3970 = load float, float addrspace(3)* %3969, align 16, !tbaa !5
  %3971 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 16), align 16, !tbaa !5
  %3972 = fmul contract float %3323, %3971
  %3973 = fsub contract float %3970, %3972
  store float %3973, float addrspace(3)* %3969, align 16, !tbaa !5
  %3974 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %3975 = load float, float addrspace(3)* %3974, align 4, !tbaa !5
  %3976 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 16), align 16, !tbaa !5
  %3977 = fmul contract float %3975, %3976
  %3978 = fsub contract float %3973, %3977
  store float %3978, float addrspace(3)* %3969, align 16, !tbaa !5
  %3979 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %3980 = load float, float addrspace(3)* %3979, align 8, !tbaa !5
  %3981 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 16), align 16, !tbaa !5
  %3982 = fmul contract float %3980, %3981
  %3983 = fsub contract float %3978, %3982
  store float %3983, float addrspace(3)* %3969, align 16, !tbaa !5
  %3984 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %3985 = load float, float addrspace(3)* %3984, align 4, !tbaa !5
  %3986 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 16), align 16, !tbaa !5
  %3987 = fmul contract float %3985, %3986
  %3988 = fsub contract float %3983, %3987
  store float %3988, float addrspace(3)* %3969, align 16, !tbaa !5
  %3989 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %3990 = load float, float addrspace(3)* %3989, align 16, !tbaa !5
  %3991 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 16), align 16, !tbaa !5
  %3992 = fmul contract float %3990, %3991
  %3993 = fsub contract float %3988, %3992
  store float %3993, float addrspace(3)* %3969, align 16, !tbaa !5
  %3994 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %3995 = load float, float addrspace(3)* %3994, align 4, !tbaa !5
  %3996 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 16), align 16, !tbaa !5
  %3997 = fmul contract float %3995, %3996
  %3998 = fsub contract float %3993, %3997
  store float %3998, float addrspace(3)* %3969, align 16, !tbaa !5
  %3999 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4000 = load float, float addrspace(3)* %3999, align 8, !tbaa !5
  %4001 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 16), align 16, !tbaa !5
  %4002 = fmul contract float %4000, %4001
  %4003 = fsub contract float %3998, %4002
  store float %4003, float addrspace(3)* %3969, align 16, !tbaa !5
  %4004 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4005 = load float, float addrspace(3)* %4004, align 4, !tbaa !5
  %4006 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 16), align 16, !tbaa !5
  %4007 = fmul contract float %4005, %4006
  %4008 = fsub contract float %4003, %4007
  store float %4008, float addrspace(3)* %3969, align 16, !tbaa !5
  %4009 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4010 = load float, float addrspace(3)* %4009, align 16, !tbaa !5
  %4011 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 16), align 16, !tbaa !5
  %4012 = fmul contract float %4010, %4011
  %4013 = fsub contract float %4008, %4012
  store float %4013, float addrspace(3)* %3969, align 16, !tbaa !5
  %4014 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4015 = load float, float addrspace(3)* %4014, align 4, !tbaa !5
  %4016 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 16), align 16, !tbaa !5
  %4017 = fmul contract float %4015, %4016
  %4018 = fsub contract float %4013, %4017
  store float %4018, float addrspace(3)* %3969, align 16, !tbaa !5
  %4019 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4020 = load float, float addrspace(3)* %4019, align 8, !tbaa !5
  %4021 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 16), align 16, !tbaa !5
  %4022 = fmul contract float %4020, %4021
  %4023 = fsub contract float %4018, %4022
  store float %4023, float addrspace(3)* %3969, align 16, !tbaa !5
  %4024 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4025 = load float, float addrspace(3)* %4024, align 4, !tbaa !5
  %4026 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 16), align 16, !tbaa !5
  %4027 = fmul contract float %4025, %4026
  %4028 = fsub contract float %4023, %4027
  store float %4028, float addrspace(3)* %3969, align 16, !tbaa !5
  %4029 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4030 = load float, float addrspace(3)* %4029, align 16, !tbaa !5
  %4031 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 16), align 16, !tbaa !5
  %4032 = fmul contract float %4030, %4031
  %4033 = fsub contract float %4028, %4032
  store float %4033, float addrspace(3)* %3969, align 16, !tbaa !5
  %4034 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4035 = load float, float addrspace(3)* %4034, align 4, !tbaa !5
  %4036 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 16), align 16, !tbaa !5
  %4037 = fmul contract float %4035, %4036
  %4038 = fsub contract float %4033, %4037
  store float %4038, float addrspace(3)* %3969, align 16, !tbaa !5
  %4039 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4040 = load float, float addrspace(3)* %4039, align 8, !tbaa !5
  %4041 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 16), align 16, !tbaa !5
  %4042 = fmul contract float %4040, %4041
  %4043 = fsub contract float %4038, %4042
  store float %4043, float addrspace(3)* %3969, align 16, !tbaa !5
  %4044 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4045 = load float, float addrspace(3)* %4044, align 4, !tbaa !5
  %4046 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 16), align 16, !tbaa !5
  %4047 = fmul contract float %4045, %4046
  %4048 = fsub contract float %4043, %4047
  store float %4048, float addrspace(3)* %3969, align 16, !tbaa !5
  %4049 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 16), align 16, !tbaa !5
  %4050 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4051 = fdiv contract float %4048, %4049
  store float %4051, float addrspace(3)* %4050, align 16, !tbaa !5
  %4052 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4053 = load float, float addrspace(3)* %4052, align 4, !tbaa !5
  %4054 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 17), align 4, !tbaa !5
  %4055 = fmul contract float %3323, %4054
  %4056 = fsub contract float %4053, %4055
  store float %4056, float addrspace(3)* %4052, align 4, !tbaa !5
  %4057 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4058 = load float, float addrspace(3)* %4057, align 4, !tbaa !5
  %4059 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 17), align 4, !tbaa !5
  %4060 = fmul contract float %4058, %4059
  %4061 = fsub contract float %4056, %4060
  store float %4061, float addrspace(3)* %4052, align 4, !tbaa !5
  %4062 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4063 = load float, float addrspace(3)* %4062, align 8, !tbaa !5
  %4064 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 17), align 4, !tbaa !5
  %4065 = fmul contract float %4063, %4064
  %4066 = fsub contract float %4061, %4065
  store float %4066, float addrspace(3)* %4052, align 4, !tbaa !5
  %4067 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4068 = load float, float addrspace(3)* %4067, align 4, !tbaa !5
  %4069 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 17), align 4, !tbaa !5
  %4070 = fmul contract float %4068, %4069
  %4071 = fsub contract float %4066, %4070
  store float %4071, float addrspace(3)* %4052, align 4, !tbaa !5
  %4072 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4073 = load float, float addrspace(3)* %4072, align 16, !tbaa !5
  %4074 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 17), align 4, !tbaa !5
  %4075 = fmul contract float %4073, %4074
  %4076 = fsub contract float %4071, %4075
  store float %4076, float addrspace(3)* %4052, align 4, !tbaa !5
  %4077 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4078 = load float, float addrspace(3)* %4077, align 4, !tbaa !5
  %4079 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 17), align 4, !tbaa !5
  %4080 = fmul contract float %4078, %4079
  %4081 = fsub contract float %4076, %4080
  store float %4081, float addrspace(3)* %4052, align 4, !tbaa !5
  %4082 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4083 = load float, float addrspace(3)* %4082, align 8, !tbaa !5
  %4084 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 17), align 4, !tbaa !5
  %4085 = fmul contract float %4083, %4084
  %4086 = fsub contract float %4081, %4085
  store float %4086, float addrspace(3)* %4052, align 4, !tbaa !5
  %4087 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4088 = load float, float addrspace(3)* %4087, align 4, !tbaa !5
  %4089 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 17), align 4, !tbaa !5
  %4090 = fmul contract float %4088, %4089
  %4091 = fsub contract float %4086, %4090
  store float %4091, float addrspace(3)* %4052, align 4, !tbaa !5
  %4092 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4093 = load float, float addrspace(3)* %4092, align 16, !tbaa !5
  %4094 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 17), align 4, !tbaa !5
  %4095 = fmul contract float %4093, %4094
  %4096 = fsub contract float %4091, %4095
  store float %4096, float addrspace(3)* %4052, align 4, !tbaa !5
  %4097 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4098 = load float, float addrspace(3)* %4097, align 4, !tbaa !5
  %4099 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 17), align 4, !tbaa !5
  %4100 = fmul contract float %4098, %4099
  %4101 = fsub contract float %4096, %4100
  store float %4101, float addrspace(3)* %4052, align 4, !tbaa !5
  %4102 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4103 = load float, float addrspace(3)* %4102, align 8, !tbaa !5
  %4104 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 17), align 4, !tbaa !5
  %4105 = fmul contract float %4103, %4104
  %4106 = fsub contract float %4101, %4105
  store float %4106, float addrspace(3)* %4052, align 4, !tbaa !5
  %4107 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4108 = load float, float addrspace(3)* %4107, align 4, !tbaa !5
  %4109 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 17), align 4, !tbaa !5
  %4110 = fmul contract float %4108, %4109
  %4111 = fsub contract float %4106, %4110
  store float %4111, float addrspace(3)* %4052, align 4, !tbaa !5
  %4112 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4113 = load float, float addrspace(3)* %4112, align 16, !tbaa !5
  %4114 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 17), align 4, !tbaa !5
  %4115 = fmul contract float %4113, %4114
  %4116 = fsub contract float %4111, %4115
  store float %4116, float addrspace(3)* %4052, align 4, !tbaa !5
  %4117 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4118 = load float, float addrspace(3)* %4117, align 4, !tbaa !5
  %4119 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 17), align 4, !tbaa !5
  %4120 = fmul contract float %4118, %4119
  %4121 = fsub contract float %4116, %4120
  store float %4121, float addrspace(3)* %4052, align 4, !tbaa !5
  %4122 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4123 = load float, float addrspace(3)* %4122, align 8, !tbaa !5
  %4124 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 17), align 4, !tbaa !5
  %4125 = fmul contract float %4123, %4124
  %4126 = fsub contract float %4121, %4125
  store float %4126, float addrspace(3)* %4052, align 4, !tbaa !5
  %4127 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4128 = load float, float addrspace(3)* %4127, align 4, !tbaa !5
  %4129 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 17), align 4, !tbaa !5
  %4130 = fmul contract float %4128, %4129
  %4131 = fsub contract float %4126, %4130
  store float %4131, float addrspace(3)* %4052, align 4, !tbaa !5
  %4132 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4133 = load float, float addrspace(3)* %4132, align 16, !tbaa !5
  %4134 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 17), align 4, !tbaa !5
  %4135 = fmul contract float %4133, %4134
  %4136 = fsub contract float %4131, %4135
  store float %4136, float addrspace(3)* %4052, align 4, !tbaa !5
  %4137 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 17), align 4, !tbaa !5
  %4138 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4139 = fdiv contract float %4136, %4137
  store float %4139, float addrspace(3)* %4138, align 4, !tbaa !5
  %4140 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4141 = load float, float addrspace(3)* %4140, align 8, !tbaa !5
  %4142 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 18), align 8, !tbaa !5
  %4143 = fmul contract float %3323, %4142
  %4144 = fsub contract float %4141, %4143
  store float %4144, float addrspace(3)* %4140, align 8, !tbaa !5
  %4145 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4146 = load float, float addrspace(3)* %4145, align 4, !tbaa !5
  %4147 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 18), align 8, !tbaa !5
  %4148 = fmul contract float %4146, %4147
  %4149 = fsub contract float %4144, %4148
  store float %4149, float addrspace(3)* %4140, align 8, !tbaa !5
  %4150 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4151 = load float, float addrspace(3)* %4150, align 8, !tbaa !5
  %4152 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 18), align 8, !tbaa !5
  %4153 = fmul contract float %4151, %4152
  %4154 = fsub contract float %4149, %4153
  store float %4154, float addrspace(3)* %4140, align 8, !tbaa !5
  %4155 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4156 = load float, float addrspace(3)* %4155, align 4, !tbaa !5
  %4157 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 18), align 8, !tbaa !5
  %4158 = fmul contract float %4156, %4157
  %4159 = fsub contract float %4154, %4158
  store float %4159, float addrspace(3)* %4140, align 8, !tbaa !5
  %4160 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4161 = load float, float addrspace(3)* %4160, align 16, !tbaa !5
  %4162 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 18), align 8, !tbaa !5
  %4163 = fmul contract float %4161, %4162
  %4164 = fsub contract float %4159, %4163
  store float %4164, float addrspace(3)* %4140, align 8, !tbaa !5
  %4165 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4166 = load float, float addrspace(3)* %4165, align 4, !tbaa !5
  %4167 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 18), align 8, !tbaa !5
  %4168 = fmul contract float %4166, %4167
  %4169 = fsub contract float %4164, %4168
  store float %4169, float addrspace(3)* %4140, align 8, !tbaa !5
  %4170 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4171 = load float, float addrspace(3)* %4170, align 8, !tbaa !5
  %4172 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 18), align 8, !tbaa !5
  %4173 = fmul contract float %4171, %4172
  %4174 = fsub contract float %4169, %4173
  store float %4174, float addrspace(3)* %4140, align 8, !tbaa !5
  %4175 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4176 = load float, float addrspace(3)* %4175, align 4, !tbaa !5
  %4177 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 18), align 8, !tbaa !5
  %4178 = fmul contract float %4176, %4177
  %4179 = fsub contract float %4174, %4178
  store float %4179, float addrspace(3)* %4140, align 8, !tbaa !5
  %4180 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4181 = load float, float addrspace(3)* %4180, align 16, !tbaa !5
  %4182 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 18), align 8, !tbaa !5
  %4183 = fmul contract float %4181, %4182
  %4184 = fsub contract float %4179, %4183
  store float %4184, float addrspace(3)* %4140, align 8, !tbaa !5
  %4185 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4186 = load float, float addrspace(3)* %4185, align 4, !tbaa !5
  %4187 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 18), align 8, !tbaa !5
  %4188 = fmul contract float %4186, %4187
  %4189 = fsub contract float %4184, %4188
  store float %4189, float addrspace(3)* %4140, align 8, !tbaa !5
  %4190 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4191 = load float, float addrspace(3)* %4190, align 8, !tbaa !5
  %4192 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 18), align 8, !tbaa !5
  %4193 = fmul contract float %4191, %4192
  %4194 = fsub contract float %4189, %4193
  store float %4194, float addrspace(3)* %4140, align 8, !tbaa !5
  %4195 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4196 = load float, float addrspace(3)* %4195, align 4, !tbaa !5
  %4197 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 18), align 8, !tbaa !5
  %4198 = fmul contract float %4196, %4197
  %4199 = fsub contract float %4194, %4198
  store float %4199, float addrspace(3)* %4140, align 8, !tbaa !5
  %4200 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4201 = load float, float addrspace(3)* %4200, align 16, !tbaa !5
  %4202 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 18), align 8, !tbaa !5
  %4203 = fmul contract float %4201, %4202
  %4204 = fsub contract float %4199, %4203
  store float %4204, float addrspace(3)* %4140, align 8, !tbaa !5
  %4205 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4206 = load float, float addrspace(3)* %4205, align 4, !tbaa !5
  %4207 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 18), align 8, !tbaa !5
  %4208 = fmul contract float %4206, %4207
  %4209 = fsub contract float %4204, %4208
  store float %4209, float addrspace(3)* %4140, align 8, !tbaa !5
  %4210 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4211 = load float, float addrspace(3)* %4210, align 8, !tbaa !5
  %4212 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 18), align 8, !tbaa !5
  %4213 = fmul contract float %4211, %4212
  %4214 = fsub contract float %4209, %4213
  store float %4214, float addrspace(3)* %4140, align 8, !tbaa !5
  %4215 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4216 = load float, float addrspace(3)* %4215, align 4, !tbaa !5
  %4217 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 18), align 8, !tbaa !5
  %4218 = fmul contract float %4216, %4217
  %4219 = fsub contract float %4214, %4218
  store float %4219, float addrspace(3)* %4140, align 8, !tbaa !5
  %4220 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4221 = load float, float addrspace(3)* %4220, align 16, !tbaa !5
  %4222 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 18), align 8, !tbaa !5
  %4223 = fmul contract float %4221, %4222
  %4224 = fsub contract float %4219, %4223
  store float %4224, float addrspace(3)* %4140, align 8, !tbaa !5
  %4225 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4226 = load float, float addrspace(3)* %4225, align 4, !tbaa !5
  %4227 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 18), align 8, !tbaa !5
  %4228 = fmul contract float %4226, %4227
  %4229 = fsub contract float %4224, %4228
  store float %4229, float addrspace(3)* %4140, align 8, !tbaa !5
  %4230 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 18), align 8, !tbaa !5
  %4231 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4232 = fdiv contract float %4229, %4230
  store float %4232, float addrspace(3)* %4231, align 8, !tbaa !5
  %4233 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4234 = load float, float addrspace(3)* %4233, align 4, !tbaa !5
  %4235 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 19), align 4, !tbaa !5
  %4236 = fmul contract float %3323, %4235
  %4237 = fsub contract float %4234, %4236
  store float %4237, float addrspace(3)* %4233, align 4, !tbaa !5
  %4238 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4239 = load float, float addrspace(3)* %4238, align 4, !tbaa !5
  %4240 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 19), align 4, !tbaa !5
  %4241 = fmul contract float %4239, %4240
  %4242 = fsub contract float %4237, %4241
  store float %4242, float addrspace(3)* %4233, align 4, !tbaa !5
  %4243 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4244 = load float, float addrspace(3)* %4243, align 8, !tbaa !5
  %4245 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 19), align 4, !tbaa !5
  %4246 = fmul contract float %4244, %4245
  %4247 = fsub contract float %4242, %4246
  store float %4247, float addrspace(3)* %4233, align 4, !tbaa !5
  %4248 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4249 = load float, float addrspace(3)* %4248, align 4, !tbaa !5
  %4250 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 19), align 4, !tbaa !5
  %4251 = fmul contract float %4249, %4250
  %4252 = fsub contract float %4247, %4251
  store float %4252, float addrspace(3)* %4233, align 4, !tbaa !5
  %4253 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4254 = load float, float addrspace(3)* %4253, align 16, !tbaa !5
  %4255 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 19), align 4, !tbaa !5
  %4256 = fmul contract float %4254, %4255
  %4257 = fsub contract float %4252, %4256
  store float %4257, float addrspace(3)* %4233, align 4, !tbaa !5
  %4258 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4259 = load float, float addrspace(3)* %4258, align 4, !tbaa !5
  %4260 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 19), align 4, !tbaa !5
  %4261 = fmul contract float %4259, %4260
  %4262 = fsub contract float %4257, %4261
  store float %4262, float addrspace(3)* %4233, align 4, !tbaa !5
  %4263 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4264 = load float, float addrspace(3)* %4263, align 8, !tbaa !5
  %4265 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 19), align 4, !tbaa !5
  %4266 = fmul contract float %4264, %4265
  %4267 = fsub contract float %4262, %4266
  store float %4267, float addrspace(3)* %4233, align 4, !tbaa !5
  %4268 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4269 = load float, float addrspace(3)* %4268, align 4, !tbaa !5
  %4270 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 19), align 4, !tbaa !5
  %4271 = fmul contract float %4269, %4270
  %4272 = fsub contract float %4267, %4271
  store float %4272, float addrspace(3)* %4233, align 4, !tbaa !5
  %4273 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4274 = load float, float addrspace(3)* %4273, align 16, !tbaa !5
  %4275 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 19), align 4, !tbaa !5
  %4276 = fmul contract float %4274, %4275
  %4277 = fsub contract float %4272, %4276
  store float %4277, float addrspace(3)* %4233, align 4, !tbaa !5
  %4278 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4279 = load float, float addrspace(3)* %4278, align 4, !tbaa !5
  %4280 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 19), align 4, !tbaa !5
  %4281 = fmul contract float %4279, %4280
  %4282 = fsub contract float %4277, %4281
  store float %4282, float addrspace(3)* %4233, align 4, !tbaa !5
  %4283 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4284 = load float, float addrspace(3)* %4283, align 8, !tbaa !5
  %4285 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 19), align 4, !tbaa !5
  %4286 = fmul contract float %4284, %4285
  %4287 = fsub contract float %4282, %4286
  store float %4287, float addrspace(3)* %4233, align 4, !tbaa !5
  %4288 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4289 = load float, float addrspace(3)* %4288, align 4, !tbaa !5
  %4290 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 19), align 4, !tbaa !5
  %4291 = fmul contract float %4289, %4290
  %4292 = fsub contract float %4287, %4291
  store float %4292, float addrspace(3)* %4233, align 4, !tbaa !5
  %4293 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4294 = load float, float addrspace(3)* %4293, align 16, !tbaa !5
  %4295 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 19), align 4, !tbaa !5
  %4296 = fmul contract float %4294, %4295
  %4297 = fsub contract float %4292, %4296
  store float %4297, float addrspace(3)* %4233, align 4, !tbaa !5
  %4298 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4299 = load float, float addrspace(3)* %4298, align 4, !tbaa !5
  %4300 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 19), align 4, !tbaa !5
  %4301 = fmul contract float %4299, %4300
  %4302 = fsub contract float %4297, %4301
  store float %4302, float addrspace(3)* %4233, align 4, !tbaa !5
  %4303 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4304 = load float, float addrspace(3)* %4303, align 8, !tbaa !5
  %4305 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 19), align 4, !tbaa !5
  %4306 = fmul contract float %4304, %4305
  %4307 = fsub contract float %4302, %4306
  store float %4307, float addrspace(3)* %4233, align 4, !tbaa !5
  %4308 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4309 = load float, float addrspace(3)* %4308, align 4, !tbaa !5
  %4310 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 19), align 4, !tbaa !5
  %4311 = fmul contract float %4309, %4310
  %4312 = fsub contract float %4307, %4311
  store float %4312, float addrspace(3)* %4233, align 4, !tbaa !5
  %4313 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4314 = load float, float addrspace(3)* %4313, align 16, !tbaa !5
  %4315 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 19), align 4, !tbaa !5
  %4316 = fmul contract float %4314, %4315
  %4317 = fsub contract float %4312, %4316
  store float %4317, float addrspace(3)* %4233, align 4, !tbaa !5
  %4318 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4319 = load float, float addrspace(3)* %4318, align 4, !tbaa !5
  %4320 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 19), align 4, !tbaa !5
  %4321 = fmul contract float %4319, %4320
  %4322 = fsub contract float %4317, %4321
  store float %4322, float addrspace(3)* %4233, align 4, !tbaa !5
  %4323 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4324 = load float, float addrspace(3)* %4323, align 8, !tbaa !5
  %4325 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 19), align 4, !tbaa !5
  %4326 = fmul contract float %4324, %4325
  %4327 = fsub contract float %4322, %4326
  store float %4327, float addrspace(3)* %4233, align 4, !tbaa !5
  %4328 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 19), align 4, !tbaa !5
  %4329 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4330 = fdiv contract float %4327, %4328
  store float %4330, float addrspace(3)* %4329, align 4, !tbaa !5
  %4331 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %4332 = load float, float addrspace(3)* %4331, align 16, !tbaa !5
  %4333 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 20), align 16, !tbaa !5
  %4334 = fmul contract float %3323, %4333
  %4335 = fsub contract float %4332, %4334
  store float %4335, float addrspace(3)* %4331, align 16, !tbaa !5
  %4336 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4337 = load float, float addrspace(3)* %4336, align 4, !tbaa !5
  %4338 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 20), align 16, !tbaa !5
  %4339 = fmul contract float %4337, %4338
  %4340 = fsub contract float %4335, %4339
  store float %4340, float addrspace(3)* %4331, align 16, !tbaa !5
  %4341 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4342 = load float, float addrspace(3)* %4341, align 8, !tbaa !5
  %4343 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 20), align 16, !tbaa !5
  %4344 = fmul contract float %4342, %4343
  %4345 = fsub contract float %4340, %4344
  store float %4345, float addrspace(3)* %4331, align 16, !tbaa !5
  %4346 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4347 = load float, float addrspace(3)* %4346, align 4, !tbaa !5
  %4348 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 20), align 16, !tbaa !5
  %4349 = fmul contract float %4347, %4348
  %4350 = fsub contract float %4345, %4349
  store float %4350, float addrspace(3)* %4331, align 16, !tbaa !5
  %4351 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4352 = load float, float addrspace(3)* %4351, align 16, !tbaa !5
  %4353 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 20), align 16, !tbaa !5
  %4354 = fmul contract float %4352, %4353
  %4355 = fsub contract float %4350, %4354
  store float %4355, float addrspace(3)* %4331, align 16, !tbaa !5
  %4356 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4357 = load float, float addrspace(3)* %4356, align 4, !tbaa !5
  %4358 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 20), align 16, !tbaa !5
  %4359 = fmul contract float %4357, %4358
  %4360 = fsub contract float %4355, %4359
  store float %4360, float addrspace(3)* %4331, align 16, !tbaa !5
  %4361 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4362 = load float, float addrspace(3)* %4361, align 8, !tbaa !5
  %4363 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 20), align 16, !tbaa !5
  %4364 = fmul contract float %4362, %4363
  %4365 = fsub contract float %4360, %4364
  store float %4365, float addrspace(3)* %4331, align 16, !tbaa !5
  %4366 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4367 = load float, float addrspace(3)* %4366, align 4, !tbaa !5
  %4368 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 20), align 16, !tbaa !5
  %4369 = fmul contract float %4367, %4368
  %4370 = fsub contract float %4365, %4369
  store float %4370, float addrspace(3)* %4331, align 16, !tbaa !5
  %4371 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4372 = load float, float addrspace(3)* %4371, align 16, !tbaa !5
  %4373 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 20), align 16, !tbaa !5
  %4374 = fmul contract float %4372, %4373
  %4375 = fsub contract float %4370, %4374
  store float %4375, float addrspace(3)* %4331, align 16, !tbaa !5
  %4376 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4377 = load float, float addrspace(3)* %4376, align 4, !tbaa !5
  %4378 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 20), align 16, !tbaa !5
  %4379 = fmul contract float %4377, %4378
  %4380 = fsub contract float %4375, %4379
  store float %4380, float addrspace(3)* %4331, align 16, !tbaa !5
  %4381 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4382 = load float, float addrspace(3)* %4381, align 8, !tbaa !5
  %4383 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 20), align 16, !tbaa !5
  %4384 = fmul contract float %4382, %4383
  %4385 = fsub contract float %4380, %4384
  store float %4385, float addrspace(3)* %4331, align 16, !tbaa !5
  %4386 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4387 = load float, float addrspace(3)* %4386, align 4, !tbaa !5
  %4388 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 20), align 16, !tbaa !5
  %4389 = fmul contract float %4387, %4388
  %4390 = fsub contract float %4385, %4389
  store float %4390, float addrspace(3)* %4331, align 16, !tbaa !5
  %4391 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4392 = load float, float addrspace(3)* %4391, align 16, !tbaa !5
  %4393 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 20), align 16, !tbaa !5
  %4394 = fmul contract float %4392, %4393
  %4395 = fsub contract float %4390, %4394
  store float %4395, float addrspace(3)* %4331, align 16, !tbaa !5
  %4396 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4397 = load float, float addrspace(3)* %4396, align 4, !tbaa !5
  %4398 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 20), align 16, !tbaa !5
  %4399 = fmul contract float %4397, %4398
  %4400 = fsub contract float %4395, %4399
  store float %4400, float addrspace(3)* %4331, align 16, !tbaa !5
  %4401 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4402 = load float, float addrspace(3)* %4401, align 8, !tbaa !5
  %4403 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 20), align 16, !tbaa !5
  %4404 = fmul contract float %4402, %4403
  %4405 = fsub contract float %4400, %4404
  store float %4405, float addrspace(3)* %4331, align 16, !tbaa !5
  %4406 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4407 = load float, float addrspace(3)* %4406, align 4, !tbaa !5
  %4408 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 20), align 16, !tbaa !5
  %4409 = fmul contract float %4407, %4408
  %4410 = fsub contract float %4405, %4409
  store float %4410, float addrspace(3)* %4331, align 16, !tbaa !5
  %4411 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4412 = load float, float addrspace(3)* %4411, align 16, !tbaa !5
  %4413 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 20), align 16, !tbaa !5
  %4414 = fmul contract float %4412, %4413
  %4415 = fsub contract float %4410, %4414
  store float %4415, float addrspace(3)* %4331, align 16, !tbaa !5
  %4416 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4417 = load float, float addrspace(3)* %4416, align 4, !tbaa !5
  %4418 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 20), align 16, !tbaa !5
  %4419 = fmul contract float %4417, %4418
  %4420 = fsub contract float %4415, %4419
  store float %4420, float addrspace(3)* %4331, align 16, !tbaa !5
  %4421 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4422 = load float, float addrspace(3)* %4421, align 8, !tbaa !5
  %4423 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 20), align 16, !tbaa !5
  %4424 = fmul contract float %4422, %4423
  %4425 = fsub contract float %4420, %4424
  store float %4425, float addrspace(3)* %4331, align 16, !tbaa !5
  %4426 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4427 = load float, float addrspace(3)* %4426, align 4, !tbaa !5
  %4428 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 20), align 16, !tbaa !5
  %4429 = fmul contract float %4427, %4428
  %4430 = fsub contract float %4425, %4429
  store float %4430, float addrspace(3)* %4331, align 16, !tbaa !5
  %4431 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 20), align 16, !tbaa !5
  %4432 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %4433 = fdiv contract float %4430, %4431
  store float %4433, float addrspace(3)* %4432, align 16, !tbaa !5
  %4434 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %4435 = load float, float addrspace(3)* %4434, align 4, !tbaa !5
  %4436 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 21), align 4, !tbaa !5
  %4437 = fmul contract float %3323, %4436
  %4438 = fsub contract float %4435, %4437
  store float %4438, float addrspace(3)* %4434, align 4, !tbaa !5
  %4439 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4440 = load float, float addrspace(3)* %4439, align 4, !tbaa !5
  %4441 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 21), align 4, !tbaa !5
  %4442 = fmul contract float %4440, %4441
  %4443 = fsub contract float %4438, %4442
  store float %4443, float addrspace(3)* %4434, align 4, !tbaa !5
  %4444 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4445 = load float, float addrspace(3)* %4444, align 8, !tbaa !5
  %4446 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 21), align 4, !tbaa !5
  %4447 = fmul contract float %4445, %4446
  %4448 = fsub contract float %4443, %4447
  store float %4448, float addrspace(3)* %4434, align 4, !tbaa !5
  %4449 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4450 = load float, float addrspace(3)* %4449, align 4, !tbaa !5
  %4451 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 21), align 4, !tbaa !5
  %4452 = fmul contract float %4450, %4451
  %4453 = fsub contract float %4448, %4452
  store float %4453, float addrspace(3)* %4434, align 4, !tbaa !5
  %4454 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4455 = load float, float addrspace(3)* %4454, align 16, !tbaa !5
  %4456 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 21), align 4, !tbaa !5
  %4457 = fmul contract float %4455, %4456
  %4458 = fsub contract float %4453, %4457
  store float %4458, float addrspace(3)* %4434, align 4, !tbaa !5
  %4459 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4460 = load float, float addrspace(3)* %4459, align 4, !tbaa !5
  %4461 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 21), align 4, !tbaa !5
  %4462 = fmul contract float %4460, %4461
  %4463 = fsub contract float %4458, %4462
  store float %4463, float addrspace(3)* %4434, align 4, !tbaa !5
  %4464 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4465 = load float, float addrspace(3)* %4464, align 8, !tbaa !5
  %4466 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 21), align 4, !tbaa !5
  %4467 = fmul contract float %4465, %4466
  %4468 = fsub contract float %4463, %4467
  store float %4468, float addrspace(3)* %4434, align 4, !tbaa !5
  %4469 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4470 = load float, float addrspace(3)* %4469, align 4, !tbaa !5
  %4471 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 21), align 4, !tbaa !5
  %4472 = fmul contract float %4470, %4471
  %4473 = fsub contract float %4468, %4472
  store float %4473, float addrspace(3)* %4434, align 4, !tbaa !5
  %4474 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4475 = load float, float addrspace(3)* %4474, align 16, !tbaa !5
  %4476 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 21), align 4, !tbaa !5
  %4477 = fmul contract float %4475, %4476
  %4478 = fsub contract float %4473, %4477
  store float %4478, float addrspace(3)* %4434, align 4, !tbaa !5
  %4479 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4480 = load float, float addrspace(3)* %4479, align 4, !tbaa !5
  %4481 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 21), align 4, !tbaa !5
  %4482 = fmul contract float %4480, %4481
  %4483 = fsub contract float %4478, %4482
  store float %4483, float addrspace(3)* %4434, align 4, !tbaa !5
  %4484 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4485 = load float, float addrspace(3)* %4484, align 8, !tbaa !5
  %4486 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 21), align 4, !tbaa !5
  %4487 = fmul contract float %4485, %4486
  %4488 = fsub contract float %4483, %4487
  store float %4488, float addrspace(3)* %4434, align 4, !tbaa !5
  %4489 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4490 = load float, float addrspace(3)* %4489, align 4, !tbaa !5
  %4491 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 21), align 4, !tbaa !5
  %4492 = fmul contract float %4490, %4491
  %4493 = fsub contract float %4488, %4492
  store float %4493, float addrspace(3)* %4434, align 4, !tbaa !5
  %4494 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4495 = load float, float addrspace(3)* %4494, align 16, !tbaa !5
  %4496 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 21), align 4, !tbaa !5
  %4497 = fmul contract float %4495, %4496
  %4498 = fsub contract float %4493, %4497
  store float %4498, float addrspace(3)* %4434, align 4, !tbaa !5
  %4499 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4500 = load float, float addrspace(3)* %4499, align 4, !tbaa !5
  %4501 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 21), align 4, !tbaa !5
  %4502 = fmul contract float %4500, %4501
  %4503 = fsub contract float %4498, %4502
  store float %4503, float addrspace(3)* %4434, align 4, !tbaa !5
  %4504 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4505 = load float, float addrspace(3)* %4504, align 8, !tbaa !5
  %4506 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 21), align 4, !tbaa !5
  %4507 = fmul contract float %4505, %4506
  %4508 = fsub contract float %4503, %4507
  store float %4508, float addrspace(3)* %4434, align 4, !tbaa !5
  %4509 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4510 = load float, float addrspace(3)* %4509, align 4, !tbaa !5
  %4511 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 21), align 4, !tbaa !5
  %4512 = fmul contract float %4510, %4511
  %4513 = fsub contract float %4508, %4512
  store float %4513, float addrspace(3)* %4434, align 4, !tbaa !5
  %4514 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4515 = load float, float addrspace(3)* %4514, align 16, !tbaa !5
  %4516 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 21), align 4, !tbaa !5
  %4517 = fmul contract float %4515, %4516
  %4518 = fsub contract float %4513, %4517
  store float %4518, float addrspace(3)* %4434, align 4, !tbaa !5
  %4519 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4520 = load float, float addrspace(3)* %4519, align 4, !tbaa !5
  %4521 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 21), align 4, !tbaa !5
  %4522 = fmul contract float %4520, %4521
  %4523 = fsub contract float %4518, %4522
  store float %4523, float addrspace(3)* %4434, align 4, !tbaa !5
  %4524 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4525 = load float, float addrspace(3)* %4524, align 8, !tbaa !5
  %4526 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 21), align 4, !tbaa !5
  %4527 = fmul contract float %4525, %4526
  %4528 = fsub contract float %4523, %4527
  store float %4528, float addrspace(3)* %4434, align 4, !tbaa !5
  %4529 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4530 = load float, float addrspace(3)* %4529, align 4, !tbaa !5
  %4531 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 21), align 4, !tbaa !5
  %4532 = fmul contract float %4530, %4531
  %4533 = fsub contract float %4528, %4532
  store float %4533, float addrspace(3)* %4434, align 4, !tbaa !5
  %4534 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %4535 = load float, float addrspace(3)* %4534, align 16, !tbaa !5
  %4536 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 21), align 4, !tbaa !5
  %4537 = fmul contract float %4535, %4536
  %4538 = fsub contract float %4533, %4537
  store float %4538, float addrspace(3)* %4434, align 4, !tbaa !5
  %4539 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 21), align 4, !tbaa !5
  %4540 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %4541 = fdiv contract float %4538, %4539
  store float %4541, float addrspace(3)* %4540, align 4, !tbaa !5
  %4542 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %4543 = load float, float addrspace(3)* %4542, align 8, !tbaa !5
  %4544 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 22), align 8, !tbaa !5
  %4545 = fmul contract float %3323, %4544
  %4546 = fsub contract float %4543, %4545
  store float %4546, float addrspace(3)* %4542, align 8, !tbaa !5
  %4547 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4548 = load float, float addrspace(3)* %4547, align 4, !tbaa !5
  %4549 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 22), align 8, !tbaa !5
  %4550 = fmul contract float %4548, %4549
  %4551 = fsub contract float %4546, %4550
  store float %4551, float addrspace(3)* %4542, align 8, !tbaa !5
  %4552 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4553 = load float, float addrspace(3)* %4552, align 8, !tbaa !5
  %4554 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 22), align 8, !tbaa !5
  %4555 = fmul contract float %4553, %4554
  %4556 = fsub contract float %4551, %4555
  store float %4556, float addrspace(3)* %4542, align 8, !tbaa !5
  %4557 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4558 = load float, float addrspace(3)* %4557, align 4, !tbaa !5
  %4559 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 22), align 8, !tbaa !5
  %4560 = fmul contract float %4558, %4559
  %4561 = fsub contract float %4556, %4560
  store float %4561, float addrspace(3)* %4542, align 8, !tbaa !5
  %4562 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4563 = load float, float addrspace(3)* %4562, align 16, !tbaa !5
  %4564 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 22), align 8, !tbaa !5
  %4565 = fmul contract float %4563, %4564
  %4566 = fsub contract float %4561, %4565
  store float %4566, float addrspace(3)* %4542, align 8, !tbaa !5
  %4567 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4568 = load float, float addrspace(3)* %4567, align 4, !tbaa !5
  %4569 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 22), align 8, !tbaa !5
  %4570 = fmul contract float %4568, %4569
  %4571 = fsub contract float %4566, %4570
  store float %4571, float addrspace(3)* %4542, align 8, !tbaa !5
  %4572 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4573 = load float, float addrspace(3)* %4572, align 8, !tbaa !5
  %4574 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 22), align 8, !tbaa !5
  %4575 = fmul contract float %4573, %4574
  %4576 = fsub contract float %4571, %4575
  store float %4576, float addrspace(3)* %4542, align 8, !tbaa !5
  %4577 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4578 = load float, float addrspace(3)* %4577, align 4, !tbaa !5
  %4579 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 22), align 8, !tbaa !5
  %4580 = fmul contract float %4578, %4579
  %4581 = fsub contract float %4576, %4580
  store float %4581, float addrspace(3)* %4542, align 8, !tbaa !5
  %4582 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4583 = load float, float addrspace(3)* %4582, align 16, !tbaa !5
  %4584 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 22), align 8, !tbaa !5
  %4585 = fmul contract float %4583, %4584
  %4586 = fsub contract float %4581, %4585
  store float %4586, float addrspace(3)* %4542, align 8, !tbaa !5
  %4587 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4588 = load float, float addrspace(3)* %4587, align 4, !tbaa !5
  %4589 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 22), align 8, !tbaa !5
  %4590 = fmul contract float %4588, %4589
  %4591 = fsub contract float %4586, %4590
  store float %4591, float addrspace(3)* %4542, align 8, !tbaa !5
  %4592 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4593 = load float, float addrspace(3)* %4592, align 8, !tbaa !5
  %4594 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 22), align 8, !tbaa !5
  %4595 = fmul contract float %4593, %4594
  %4596 = fsub contract float %4591, %4595
  store float %4596, float addrspace(3)* %4542, align 8, !tbaa !5
  %4597 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4598 = load float, float addrspace(3)* %4597, align 4, !tbaa !5
  %4599 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 22), align 8, !tbaa !5
  %4600 = fmul contract float %4598, %4599
  %4601 = fsub contract float %4596, %4600
  store float %4601, float addrspace(3)* %4542, align 8, !tbaa !5
  %4602 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4603 = load float, float addrspace(3)* %4602, align 16, !tbaa !5
  %4604 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 22), align 8, !tbaa !5
  %4605 = fmul contract float %4603, %4604
  %4606 = fsub contract float %4601, %4605
  store float %4606, float addrspace(3)* %4542, align 8, !tbaa !5
  %4607 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4608 = load float, float addrspace(3)* %4607, align 4, !tbaa !5
  %4609 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 22), align 8, !tbaa !5
  %4610 = fmul contract float %4608, %4609
  %4611 = fsub contract float %4606, %4610
  store float %4611, float addrspace(3)* %4542, align 8, !tbaa !5
  %4612 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4613 = load float, float addrspace(3)* %4612, align 8, !tbaa !5
  %4614 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 22), align 8, !tbaa !5
  %4615 = fmul contract float %4613, %4614
  %4616 = fsub contract float %4611, %4615
  store float %4616, float addrspace(3)* %4542, align 8, !tbaa !5
  %4617 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4618 = load float, float addrspace(3)* %4617, align 4, !tbaa !5
  %4619 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 22), align 8, !tbaa !5
  %4620 = fmul contract float %4618, %4619
  %4621 = fsub contract float %4616, %4620
  store float %4621, float addrspace(3)* %4542, align 8, !tbaa !5
  %4622 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4623 = load float, float addrspace(3)* %4622, align 16, !tbaa !5
  %4624 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 22), align 8, !tbaa !5
  %4625 = fmul contract float %4623, %4624
  %4626 = fsub contract float %4621, %4625
  store float %4626, float addrspace(3)* %4542, align 8, !tbaa !5
  %4627 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4628 = load float, float addrspace(3)* %4627, align 4, !tbaa !5
  %4629 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 22), align 8, !tbaa !5
  %4630 = fmul contract float %4628, %4629
  %4631 = fsub contract float %4626, %4630
  store float %4631, float addrspace(3)* %4542, align 8, !tbaa !5
  %4632 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4633 = load float, float addrspace(3)* %4632, align 8, !tbaa !5
  %4634 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 22), align 8, !tbaa !5
  %4635 = fmul contract float %4633, %4634
  %4636 = fsub contract float %4631, %4635
  store float %4636, float addrspace(3)* %4542, align 8, !tbaa !5
  %4637 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4638 = load float, float addrspace(3)* %4637, align 4, !tbaa !5
  %4639 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 22), align 8, !tbaa !5
  %4640 = fmul contract float %4638, %4639
  %4641 = fsub contract float %4636, %4640
  store float %4641, float addrspace(3)* %4542, align 8, !tbaa !5
  %4642 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %4643 = load float, float addrspace(3)* %4642, align 16, !tbaa !5
  %4644 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 22), align 8, !tbaa !5
  %4645 = fmul contract float %4643, %4644
  %4646 = fsub contract float %4641, %4645
  store float %4646, float addrspace(3)* %4542, align 8, !tbaa !5
  %4647 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %4648 = load float, float addrspace(3)* %4647, align 4, !tbaa !5
  %4649 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 22), align 8, !tbaa !5
  %4650 = fmul contract float %4648, %4649
  %4651 = fsub contract float %4646, %4650
  store float %4651, float addrspace(3)* %4542, align 8, !tbaa !5
  %4652 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 22), align 8, !tbaa !5
  %4653 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %4654 = fdiv contract float %4651, %4652
  store float %4654, float addrspace(3)* %4653, align 8, !tbaa !5
  %4655 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %4656 = load float, float addrspace(3)* %4655, align 4, !tbaa !5
  %4657 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 23), align 4, !tbaa !5
  %4658 = fmul contract float %3323, %4657
  %4659 = fsub contract float %4656, %4658
  store float %4659, float addrspace(3)* %4655, align 4, !tbaa !5
  %4660 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4661 = load float, float addrspace(3)* %4660, align 4, !tbaa !5
  %4662 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 23), align 4, !tbaa !5
  %4663 = fmul contract float %4661, %4662
  %4664 = fsub contract float %4659, %4663
  store float %4664, float addrspace(3)* %4655, align 4, !tbaa !5
  %4665 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4666 = load float, float addrspace(3)* %4665, align 8, !tbaa !5
  %4667 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 23), align 4, !tbaa !5
  %4668 = fmul contract float %4666, %4667
  %4669 = fsub contract float %4664, %4668
  store float %4669, float addrspace(3)* %4655, align 4, !tbaa !5
  %4670 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4671 = load float, float addrspace(3)* %4670, align 4, !tbaa !5
  %4672 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 23), align 4, !tbaa !5
  %4673 = fmul contract float %4671, %4672
  %4674 = fsub contract float %4669, %4673
  store float %4674, float addrspace(3)* %4655, align 4, !tbaa !5
  %4675 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4676 = load float, float addrspace(3)* %4675, align 16, !tbaa !5
  %4677 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 23), align 4, !tbaa !5
  %4678 = fmul contract float %4676, %4677
  %4679 = fsub contract float %4674, %4678
  store float %4679, float addrspace(3)* %4655, align 4, !tbaa !5
  %4680 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4681 = load float, float addrspace(3)* %4680, align 4, !tbaa !5
  %4682 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 23), align 4, !tbaa !5
  %4683 = fmul contract float %4681, %4682
  %4684 = fsub contract float %4679, %4683
  store float %4684, float addrspace(3)* %4655, align 4, !tbaa !5
  %4685 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4686 = load float, float addrspace(3)* %4685, align 8, !tbaa !5
  %4687 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 23), align 4, !tbaa !5
  %4688 = fmul contract float %4686, %4687
  %4689 = fsub contract float %4684, %4688
  store float %4689, float addrspace(3)* %4655, align 4, !tbaa !5
  %4690 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4691 = load float, float addrspace(3)* %4690, align 4, !tbaa !5
  %4692 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 23), align 4, !tbaa !5
  %4693 = fmul contract float %4691, %4692
  %4694 = fsub contract float %4689, %4693
  store float %4694, float addrspace(3)* %4655, align 4, !tbaa !5
  %4695 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4696 = load float, float addrspace(3)* %4695, align 16, !tbaa !5
  %4697 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 23), align 4, !tbaa !5
  %4698 = fmul contract float %4696, %4697
  %4699 = fsub contract float %4694, %4698
  store float %4699, float addrspace(3)* %4655, align 4, !tbaa !5
  %4700 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4701 = load float, float addrspace(3)* %4700, align 4, !tbaa !5
  %4702 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 23), align 4, !tbaa !5
  %4703 = fmul contract float %4701, %4702
  %4704 = fsub contract float %4699, %4703
  store float %4704, float addrspace(3)* %4655, align 4, !tbaa !5
  %4705 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4706 = load float, float addrspace(3)* %4705, align 8, !tbaa !5
  %4707 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 23), align 4, !tbaa !5
  %4708 = fmul contract float %4706, %4707
  %4709 = fsub contract float %4704, %4708
  store float %4709, float addrspace(3)* %4655, align 4, !tbaa !5
  %4710 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4711 = load float, float addrspace(3)* %4710, align 4, !tbaa !5
  %4712 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 23), align 4, !tbaa !5
  %4713 = fmul contract float %4711, %4712
  %4714 = fsub contract float %4709, %4713
  store float %4714, float addrspace(3)* %4655, align 4, !tbaa !5
  %4715 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4716 = load float, float addrspace(3)* %4715, align 16, !tbaa !5
  %4717 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 23), align 4, !tbaa !5
  %4718 = fmul contract float %4716, %4717
  %4719 = fsub contract float %4714, %4718
  store float %4719, float addrspace(3)* %4655, align 4, !tbaa !5
  %4720 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4721 = load float, float addrspace(3)* %4720, align 4, !tbaa !5
  %4722 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 23), align 4, !tbaa !5
  %4723 = fmul contract float %4721, %4722
  %4724 = fsub contract float %4719, %4723
  store float %4724, float addrspace(3)* %4655, align 4, !tbaa !5
  %4725 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4726 = load float, float addrspace(3)* %4725, align 8, !tbaa !5
  %4727 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 23), align 4, !tbaa !5
  %4728 = fmul contract float %4726, %4727
  %4729 = fsub contract float %4724, %4728
  store float %4729, float addrspace(3)* %4655, align 4, !tbaa !5
  %4730 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4731 = load float, float addrspace(3)* %4730, align 4, !tbaa !5
  %4732 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 23), align 4, !tbaa !5
  %4733 = fmul contract float %4731, %4732
  %4734 = fsub contract float %4729, %4733
  store float %4734, float addrspace(3)* %4655, align 4, !tbaa !5
  %4735 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4736 = load float, float addrspace(3)* %4735, align 16, !tbaa !5
  %4737 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 23), align 4, !tbaa !5
  %4738 = fmul contract float %4736, %4737
  %4739 = fsub contract float %4734, %4738
  store float %4739, float addrspace(3)* %4655, align 4, !tbaa !5
  %4740 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4741 = load float, float addrspace(3)* %4740, align 4, !tbaa !5
  %4742 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 23), align 4, !tbaa !5
  %4743 = fmul contract float %4741, %4742
  %4744 = fsub contract float %4739, %4743
  store float %4744, float addrspace(3)* %4655, align 4, !tbaa !5
  %4745 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4746 = load float, float addrspace(3)* %4745, align 8, !tbaa !5
  %4747 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 23), align 4, !tbaa !5
  %4748 = fmul contract float %4746, %4747
  %4749 = fsub contract float %4744, %4748
  store float %4749, float addrspace(3)* %4655, align 4, !tbaa !5
  %4750 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4751 = load float, float addrspace(3)* %4750, align 4, !tbaa !5
  %4752 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 23), align 4, !tbaa !5
  %4753 = fmul contract float %4751, %4752
  %4754 = fsub contract float %4749, %4753
  store float %4754, float addrspace(3)* %4655, align 4, !tbaa !5
  %4755 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %4756 = load float, float addrspace(3)* %4755, align 16, !tbaa !5
  %4757 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 23), align 4, !tbaa !5
  %4758 = fmul contract float %4756, %4757
  %4759 = fsub contract float %4754, %4758
  store float %4759, float addrspace(3)* %4655, align 4, !tbaa !5
  %4760 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %4761 = load float, float addrspace(3)* %4760, align 4, !tbaa !5
  %4762 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 23), align 4, !tbaa !5
  %4763 = fmul contract float %4761, %4762
  %4764 = fsub contract float %4759, %4763
  store float %4764, float addrspace(3)* %4655, align 4, !tbaa !5
  %4765 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %4766 = load float, float addrspace(3)* %4765, align 8, !tbaa !5
  %4767 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 23), align 4, !tbaa !5
  %4768 = fmul contract float %4766, %4767
  %4769 = fsub contract float %4764, %4768
  store float %4769, float addrspace(3)* %4655, align 4, !tbaa !5
  %4770 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 23), align 4, !tbaa !5
  %4771 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %4772 = fdiv contract float %4769, %4770
  store float %4772, float addrspace(3)* %4771, align 4, !tbaa !5
  %4773 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %4774 = load float, float addrspace(3)* %4773, align 16, !tbaa !5
  %4775 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 24), align 16, !tbaa !5
  %4776 = fmul contract float %3323, %4775
  %4777 = fsub contract float %4774, %4776
  store float %4777, float addrspace(3)* %4773, align 16, !tbaa !5
  %4778 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4779 = load float, float addrspace(3)* %4778, align 4, !tbaa !5
  %4780 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 24), align 16, !tbaa !5
  %4781 = fmul contract float %4779, %4780
  %4782 = fsub contract float %4777, %4781
  store float %4782, float addrspace(3)* %4773, align 16, !tbaa !5
  %4783 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4784 = load float, float addrspace(3)* %4783, align 8, !tbaa !5
  %4785 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 24), align 16, !tbaa !5
  %4786 = fmul contract float %4784, %4785
  %4787 = fsub contract float %4782, %4786
  store float %4787, float addrspace(3)* %4773, align 16, !tbaa !5
  %4788 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4789 = load float, float addrspace(3)* %4788, align 4, !tbaa !5
  %4790 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 24), align 16, !tbaa !5
  %4791 = fmul contract float %4789, %4790
  %4792 = fsub contract float %4787, %4791
  store float %4792, float addrspace(3)* %4773, align 16, !tbaa !5
  %4793 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4794 = load float, float addrspace(3)* %4793, align 16, !tbaa !5
  %4795 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 24), align 16, !tbaa !5
  %4796 = fmul contract float %4794, %4795
  %4797 = fsub contract float %4792, %4796
  store float %4797, float addrspace(3)* %4773, align 16, !tbaa !5
  %4798 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4799 = load float, float addrspace(3)* %4798, align 4, !tbaa !5
  %4800 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 24), align 16, !tbaa !5
  %4801 = fmul contract float %4799, %4800
  %4802 = fsub contract float %4797, %4801
  store float %4802, float addrspace(3)* %4773, align 16, !tbaa !5
  %4803 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4804 = load float, float addrspace(3)* %4803, align 8, !tbaa !5
  %4805 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 24), align 16, !tbaa !5
  %4806 = fmul contract float %4804, %4805
  %4807 = fsub contract float %4802, %4806
  store float %4807, float addrspace(3)* %4773, align 16, !tbaa !5
  %4808 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4809 = load float, float addrspace(3)* %4808, align 4, !tbaa !5
  %4810 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 24), align 16, !tbaa !5
  %4811 = fmul contract float %4809, %4810
  %4812 = fsub contract float %4807, %4811
  store float %4812, float addrspace(3)* %4773, align 16, !tbaa !5
  %4813 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4814 = load float, float addrspace(3)* %4813, align 16, !tbaa !5
  %4815 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 24), align 16, !tbaa !5
  %4816 = fmul contract float %4814, %4815
  %4817 = fsub contract float %4812, %4816
  store float %4817, float addrspace(3)* %4773, align 16, !tbaa !5
  %4818 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4819 = load float, float addrspace(3)* %4818, align 4, !tbaa !5
  %4820 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 24), align 16, !tbaa !5
  %4821 = fmul contract float %4819, %4820
  %4822 = fsub contract float %4817, %4821
  store float %4822, float addrspace(3)* %4773, align 16, !tbaa !5
  %4823 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4824 = load float, float addrspace(3)* %4823, align 8, !tbaa !5
  %4825 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 24), align 16, !tbaa !5
  %4826 = fmul contract float %4824, %4825
  %4827 = fsub contract float %4822, %4826
  store float %4827, float addrspace(3)* %4773, align 16, !tbaa !5
  %4828 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4829 = load float, float addrspace(3)* %4828, align 4, !tbaa !5
  %4830 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 24), align 16, !tbaa !5
  %4831 = fmul contract float %4829, %4830
  %4832 = fsub contract float %4827, %4831
  store float %4832, float addrspace(3)* %4773, align 16, !tbaa !5
  %4833 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4834 = load float, float addrspace(3)* %4833, align 16, !tbaa !5
  %4835 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 24), align 16, !tbaa !5
  %4836 = fmul contract float %4834, %4835
  %4837 = fsub contract float %4832, %4836
  store float %4837, float addrspace(3)* %4773, align 16, !tbaa !5
  %4838 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4839 = load float, float addrspace(3)* %4838, align 4, !tbaa !5
  %4840 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 24), align 16, !tbaa !5
  %4841 = fmul contract float %4839, %4840
  %4842 = fsub contract float %4837, %4841
  store float %4842, float addrspace(3)* %4773, align 16, !tbaa !5
  %4843 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4844 = load float, float addrspace(3)* %4843, align 8, !tbaa !5
  %4845 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 24), align 16, !tbaa !5
  %4846 = fmul contract float %4844, %4845
  %4847 = fsub contract float %4842, %4846
  store float %4847, float addrspace(3)* %4773, align 16, !tbaa !5
  %4848 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4849 = load float, float addrspace(3)* %4848, align 4, !tbaa !5
  %4850 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 24), align 16, !tbaa !5
  %4851 = fmul contract float %4849, %4850
  %4852 = fsub contract float %4847, %4851
  store float %4852, float addrspace(3)* %4773, align 16, !tbaa !5
  %4853 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4854 = load float, float addrspace(3)* %4853, align 16, !tbaa !5
  %4855 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 24), align 16, !tbaa !5
  %4856 = fmul contract float %4854, %4855
  %4857 = fsub contract float %4852, %4856
  store float %4857, float addrspace(3)* %4773, align 16, !tbaa !5
  %4858 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4859 = load float, float addrspace(3)* %4858, align 4, !tbaa !5
  %4860 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 24), align 16, !tbaa !5
  %4861 = fmul contract float %4859, %4860
  %4862 = fsub contract float %4857, %4861
  store float %4862, float addrspace(3)* %4773, align 16, !tbaa !5
  %4863 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4864 = load float, float addrspace(3)* %4863, align 8, !tbaa !5
  %4865 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 24), align 16, !tbaa !5
  %4866 = fmul contract float %4864, %4865
  %4867 = fsub contract float %4862, %4866
  store float %4867, float addrspace(3)* %4773, align 16, !tbaa !5
  %4868 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4869 = load float, float addrspace(3)* %4868, align 4, !tbaa !5
  %4870 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 24), align 16, !tbaa !5
  %4871 = fmul contract float %4869, %4870
  %4872 = fsub contract float %4867, %4871
  store float %4872, float addrspace(3)* %4773, align 16, !tbaa !5
  %4873 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %4874 = load float, float addrspace(3)* %4873, align 16, !tbaa !5
  %4875 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 24), align 16, !tbaa !5
  %4876 = fmul contract float %4874, %4875
  %4877 = fsub contract float %4872, %4876
  store float %4877, float addrspace(3)* %4773, align 16, !tbaa !5
  %4878 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %4879 = load float, float addrspace(3)* %4878, align 4, !tbaa !5
  %4880 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 24), align 16, !tbaa !5
  %4881 = fmul contract float %4879, %4880
  %4882 = fsub contract float %4877, %4881
  store float %4882, float addrspace(3)* %4773, align 16, !tbaa !5
  %4883 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %4884 = load float, float addrspace(3)* %4883, align 8, !tbaa !5
  %4885 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 24), align 16, !tbaa !5
  %4886 = fmul contract float %4884, %4885
  %4887 = fsub contract float %4882, %4886
  store float %4887, float addrspace(3)* %4773, align 16, !tbaa !5
  %4888 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %4889 = load float, float addrspace(3)* %4888, align 4, !tbaa !5
  %4890 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 24), align 16, !tbaa !5
  %4891 = fmul contract float %4889, %4890
  %4892 = fsub contract float %4887, %4891
  store float %4892, float addrspace(3)* %4773, align 16, !tbaa !5
  %4893 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 24), align 16, !tbaa !5
  %4894 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %4895 = fdiv contract float %4892, %4893
  store float %4895, float addrspace(3)* %4894, align 16, !tbaa !5
  %4896 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %4897 = load float, float addrspace(3)* %4896, align 4, !tbaa !5
  %4898 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 25), align 4, !tbaa !5
  %4899 = fmul contract float %3323, %4898
  %4900 = fsub contract float %4897, %4899
  store float %4900, float addrspace(3)* %4896, align 4, !tbaa !5
  %4901 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %4902 = load float, float addrspace(3)* %4901, align 4, !tbaa !5
  %4903 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 25), align 4, !tbaa !5
  %4904 = fmul contract float %4902, %4903
  %4905 = fsub contract float %4900, %4904
  store float %4905, float addrspace(3)* %4896, align 4, !tbaa !5
  %4906 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %4907 = load float, float addrspace(3)* %4906, align 8, !tbaa !5
  %4908 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 25), align 4, !tbaa !5
  %4909 = fmul contract float %4907, %4908
  %4910 = fsub contract float %4905, %4909
  store float %4910, float addrspace(3)* %4896, align 4, !tbaa !5
  %4911 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %4912 = load float, float addrspace(3)* %4911, align 4, !tbaa !5
  %4913 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 25), align 4, !tbaa !5
  %4914 = fmul contract float %4912, %4913
  %4915 = fsub contract float %4910, %4914
  store float %4915, float addrspace(3)* %4896, align 4, !tbaa !5
  %4916 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %4917 = load float, float addrspace(3)* %4916, align 16, !tbaa !5
  %4918 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 25), align 4, !tbaa !5
  %4919 = fmul contract float %4917, %4918
  %4920 = fsub contract float %4915, %4919
  store float %4920, float addrspace(3)* %4896, align 4, !tbaa !5
  %4921 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %4922 = load float, float addrspace(3)* %4921, align 4, !tbaa !5
  %4923 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 25), align 4, !tbaa !5
  %4924 = fmul contract float %4922, %4923
  %4925 = fsub contract float %4920, %4924
  store float %4925, float addrspace(3)* %4896, align 4, !tbaa !5
  %4926 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %4927 = load float, float addrspace(3)* %4926, align 8, !tbaa !5
  %4928 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 25), align 4, !tbaa !5
  %4929 = fmul contract float %4927, %4928
  %4930 = fsub contract float %4925, %4929
  store float %4930, float addrspace(3)* %4896, align 4, !tbaa !5
  %4931 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %4932 = load float, float addrspace(3)* %4931, align 4, !tbaa !5
  %4933 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 25), align 4, !tbaa !5
  %4934 = fmul contract float %4932, %4933
  %4935 = fsub contract float %4930, %4934
  store float %4935, float addrspace(3)* %4896, align 4, !tbaa !5
  %4936 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %4937 = load float, float addrspace(3)* %4936, align 16, !tbaa !5
  %4938 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 25), align 4, !tbaa !5
  %4939 = fmul contract float %4937, %4938
  %4940 = fsub contract float %4935, %4939
  store float %4940, float addrspace(3)* %4896, align 4, !tbaa !5
  %4941 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %4942 = load float, float addrspace(3)* %4941, align 4, !tbaa !5
  %4943 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 25), align 4, !tbaa !5
  %4944 = fmul contract float %4942, %4943
  %4945 = fsub contract float %4940, %4944
  store float %4945, float addrspace(3)* %4896, align 4, !tbaa !5
  %4946 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %4947 = load float, float addrspace(3)* %4946, align 8, !tbaa !5
  %4948 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 25), align 4, !tbaa !5
  %4949 = fmul contract float %4947, %4948
  %4950 = fsub contract float %4945, %4949
  store float %4950, float addrspace(3)* %4896, align 4, !tbaa !5
  %4951 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %4952 = load float, float addrspace(3)* %4951, align 4, !tbaa !5
  %4953 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 25), align 4, !tbaa !5
  %4954 = fmul contract float %4952, %4953
  %4955 = fsub contract float %4950, %4954
  store float %4955, float addrspace(3)* %4896, align 4, !tbaa !5
  %4956 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %4957 = load float, float addrspace(3)* %4956, align 16, !tbaa !5
  %4958 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 25), align 4, !tbaa !5
  %4959 = fmul contract float %4957, %4958
  %4960 = fsub contract float %4955, %4959
  store float %4960, float addrspace(3)* %4896, align 4, !tbaa !5
  %4961 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %4962 = load float, float addrspace(3)* %4961, align 4, !tbaa !5
  %4963 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 25), align 4, !tbaa !5
  %4964 = fmul contract float %4962, %4963
  %4965 = fsub contract float %4960, %4964
  store float %4965, float addrspace(3)* %4896, align 4, !tbaa !5
  %4966 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %4967 = load float, float addrspace(3)* %4966, align 8, !tbaa !5
  %4968 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 25), align 4, !tbaa !5
  %4969 = fmul contract float %4967, %4968
  %4970 = fsub contract float %4965, %4969
  store float %4970, float addrspace(3)* %4896, align 4, !tbaa !5
  %4971 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %4972 = load float, float addrspace(3)* %4971, align 4, !tbaa !5
  %4973 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 25), align 4, !tbaa !5
  %4974 = fmul contract float %4972, %4973
  %4975 = fsub contract float %4970, %4974
  store float %4975, float addrspace(3)* %4896, align 4, !tbaa !5
  %4976 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %4977 = load float, float addrspace(3)* %4976, align 16, !tbaa !5
  %4978 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 25), align 4, !tbaa !5
  %4979 = fmul contract float %4977, %4978
  %4980 = fsub contract float %4975, %4979
  store float %4980, float addrspace(3)* %4896, align 4, !tbaa !5
  %4981 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %4982 = load float, float addrspace(3)* %4981, align 4, !tbaa !5
  %4983 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 25), align 4, !tbaa !5
  %4984 = fmul contract float %4982, %4983
  %4985 = fsub contract float %4980, %4984
  store float %4985, float addrspace(3)* %4896, align 4, !tbaa !5
  %4986 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %4987 = load float, float addrspace(3)* %4986, align 8, !tbaa !5
  %4988 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 25), align 4, !tbaa !5
  %4989 = fmul contract float %4987, %4988
  %4990 = fsub contract float %4985, %4989
  store float %4990, float addrspace(3)* %4896, align 4, !tbaa !5
  %4991 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %4992 = load float, float addrspace(3)* %4991, align 4, !tbaa !5
  %4993 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 25), align 4, !tbaa !5
  %4994 = fmul contract float %4992, %4993
  %4995 = fsub contract float %4990, %4994
  store float %4995, float addrspace(3)* %4896, align 4, !tbaa !5
  %4996 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %4997 = load float, float addrspace(3)* %4996, align 16, !tbaa !5
  %4998 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 25), align 4, !tbaa !5
  %4999 = fmul contract float %4997, %4998
  %5000 = fsub contract float %4995, %4999
  store float %5000, float addrspace(3)* %4896, align 4, !tbaa !5
  %5001 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %5002 = load float, float addrspace(3)* %5001, align 4, !tbaa !5
  %5003 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 25), align 4, !tbaa !5
  %5004 = fmul contract float %5002, %5003
  %5005 = fsub contract float %5000, %5004
  store float %5005, float addrspace(3)* %4896, align 4, !tbaa !5
  %5006 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %5007 = load float, float addrspace(3)* %5006, align 8, !tbaa !5
  %5008 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 25), align 4, !tbaa !5
  %5009 = fmul contract float %5007, %5008
  %5010 = fsub contract float %5005, %5009
  store float %5010, float addrspace(3)* %4896, align 4, !tbaa !5
  %5011 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %5012 = load float, float addrspace(3)* %5011, align 4, !tbaa !5
  %5013 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 25), align 4, !tbaa !5
  %5014 = fmul contract float %5012, %5013
  %5015 = fsub contract float %5010, %5014
  store float %5015, float addrspace(3)* %4896, align 4, !tbaa !5
  %5016 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %5017 = load float, float addrspace(3)* %5016, align 16, !tbaa !5
  %5018 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 25), align 4, !tbaa !5
  %5019 = fmul contract float %5017, %5018
  %5020 = fsub contract float %5015, %5019
  store float %5020, float addrspace(3)* %4896, align 4, !tbaa !5
  %5021 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 25), align 4, !tbaa !5
  %5022 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %5023 = fdiv contract float %5020, %5021
  store float %5023, float addrspace(3)* %5022, align 4, !tbaa !5
  %5024 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 26
  %5025 = load float, float addrspace(3)* %5024, align 8, !tbaa !5
  %5026 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 26), align 8, !tbaa !5
  %5027 = fmul contract float %3323, %5026
  %5028 = fsub contract float %5025, %5027
  store float %5028, float addrspace(3)* %5024, align 8, !tbaa !5
  %5029 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %5030 = load float, float addrspace(3)* %5029, align 4, !tbaa !5
  %5031 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 26), align 8, !tbaa !5
  %5032 = fmul contract float %5030, %5031
  %5033 = fsub contract float %5028, %5032
  store float %5033, float addrspace(3)* %5024, align 8, !tbaa !5
  %5034 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %5035 = load float, float addrspace(3)* %5034, align 8, !tbaa !5
  %5036 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 26), align 8, !tbaa !5
  %5037 = fmul contract float %5035, %5036
  %5038 = fsub contract float %5033, %5037
  store float %5038, float addrspace(3)* %5024, align 8, !tbaa !5
  %5039 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %5040 = load float, float addrspace(3)* %5039, align 4, !tbaa !5
  %5041 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 26), align 8, !tbaa !5
  %5042 = fmul contract float %5040, %5041
  %5043 = fsub contract float %5038, %5042
  store float %5043, float addrspace(3)* %5024, align 8, !tbaa !5
  %5044 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %5045 = load float, float addrspace(3)* %5044, align 16, !tbaa !5
  %5046 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 26), align 8, !tbaa !5
  %5047 = fmul contract float %5045, %5046
  %5048 = fsub contract float %5043, %5047
  store float %5048, float addrspace(3)* %5024, align 8, !tbaa !5
  %5049 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %5050 = load float, float addrspace(3)* %5049, align 4, !tbaa !5
  %5051 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 26), align 8, !tbaa !5
  %5052 = fmul contract float %5050, %5051
  %5053 = fsub contract float %5048, %5052
  store float %5053, float addrspace(3)* %5024, align 8, !tbaa !5
  %5054 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %5055 = load float, float addrspace(3)* %5054, align 8, !tbaa !5
  %5056 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 26), align 8, !tbaa !5
  %5057 = fmul contract float %5055, %5056
  %5058 = fsub contract float %5053, %5057
  store float %5058, float addrspace(3)* %5024, align 8, !tbaa !5
  %5059 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %5060 = load float, float addrspace(3)* %5059, align 4, !tbaa !5
  %5061 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 26), align 8, !tbaa !5
  %5062 = fmul contract float %5060, %5061
  %5063 = fsub contract float %5058, %5062
  store float %5063, float addrspace(3)* %5024, align 8, !tbaa !5
  %5064 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %5065 = load float, float addrspace(3)* %5064, align 16, !tbaa !5
  %5066 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 26), align 8, !tbaa !5
  %5067 = fmul contract float %5065, %5066
  %5068 = fsub contract float %5063, %5067
  store float %5068, float addrspace(3)* %5024, align 8, !tbaa !5
  %5069 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %5070 = load float, float addrspace(3)* %5069, align 4, !tbaa !5
  %5071 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 26), align 8, !tbaa !5
  %5072 = fmul contract float %5070, %5071
  %5073 = fsub contract float %5068, %5072
  store float %5073, float addrspace(3)* %5024, align 8, !tbaa !5
  %5074 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %5075 = load float, float addrspace(3)* %5074, align 8, !tbaa !5
  %5076 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 26), align 8, !tbaa !5
  %5077 = fmul contract float %5075, %5076
  %5078 = fsub contract float %5073, %5077
  store float %5078, float addrspace(3)* %5024, align 8, !tbaa !5
  %5079 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %5080 = load float, float addrspace(3)* %5079, align 4, !tbaa !5
  %5081 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 26), align 8, !tbaa !5
  %5082 = fmul contract float %5080, %5081
  %5083 = fsub contract float %5078, %5082
  store float %5083, float addrspace(3)* %5024, align 8, !tbaa !5
  %5084 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %5085 = load float, float addrspace(3)* %5084, align 16, !tbaa !5
  %5086 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 26), align 8, !tbaa !5
  %5087 = fmul contract float %5085, %5086
  %5088 = fsub contract float %5083, %5087
  store float %5088, float addrspace(3)* %5024, align 8, !tbaa !5
  %5089 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %5090 = load float, float addrspace(3)* %5089, align 4, !tbaa !5
  %5091 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 26), align 8, !tbaa !5
  %5092 = fmul contract float %5090, %5091
  %5093 = fsub contract float %5088, %5092
  store float %5093, float addrspace(3)* %5024, align 8, !tbaa !5
  %5094 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %5095 = load float, float addrspace(3)* %5094, align 8, !tbaa !5
  %5096 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 26), align 8, !tbaa !5
  %5097 = fmul contract float %5095, %5096
  %5098 = fsub contract float %5093, %5097
  store float %5098, float addrspace(3)* %5024, align 8, !tbaa !5
  %5099 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %5100 = load float, float addrspace(3)* %5099, align 4, !tbaa !5
  %5101 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 26), align 8, !tbaa !5
  %5102 = fmul contract float %5100, %5101
  %5103 = fsub contract float %5098, %5102
  store float %5103, float addrspace(3)* %5024, align 8, !tbaa !5
  %5104 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %5105 = load float, float addrspace(3)* %5104, align 16, !tbaa !5
  %5106 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 26), align 8, !tbaa !5
  %5107 = fmul contract float %5105, %5106
  %5108 = fsub contract float %5103, %5107
  store float %5108, float addrspace(3)* %5024, align 8, !tbaa !5
  %5109 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %5110 = load float, float addrspace(3)* %5109, align 4, !tbaa !5
  %5111 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 26), align 8, !tbaa !5
  %5112 = fmul contract float %5110, %5111
  %5113 = fsub contract float %5108, %5112
  store float %5113, float addrspace(3)* %5024, align 8, !tbaa !5
  %5114 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %5115 = load float, float addrspace(3)* %5114, align 8, !tbaa !5
  %5116 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 26), align 8, !tbaa !5
  %5117 = fmul contract float %5115, %5116
  %5118 = fsub contract float %5113, %5117
  store float %5118, float addrspace(3)* %5024, align 8, !tbaa !5
  %5119 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %5120 = load float, float addrspace(3)* %5119, align 4, !tbaa !5
  %5121 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 26), align 8, !tbaa !5
  %5122 = fmul contract float %5120, %5121
  %5123 = fsub contract float %5118, %5122
  store float %5123, float addrspace(3)* %5024, align 8, !tbaa !5
  %5124 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %5125 = load float, float addrspace(3)* %5124, align 16, !tbaa !5
  %5126 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 26), align 8, !tbaa !5
  %5127 = fmul contract float %5125, %5126
  %5128 = fsub contract float %5123, %5127
  store float %5128, float addrspace(3)* %5024, align 8, !tbaa !5
  %5129 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %5130 = load float, float addrspace(3)* %5129, align 4, !tbaa !5
  %5131 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 26), align 8, !tbaa !5
  %5132 = fmul contract float %5130, %5131
  %5133 = fsub contract float %5128, %5132
  store float %5133, float addrspace(3)* %5024, align 8, !tbaa !5
  %5134 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %5135 = load float, float addrspace(3)* %5134, align 8, !tbaa !5
  %5136 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 26), align 8, !tbaa !5
  %5137 = fmul contract float %5135, %5136
  %5138 = fsub contract float %5133, %5137
  store float %5138, float addrspace(3)* %5024, align 8, !tbaa !5
  %5139 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %5140 = load float, float addrspace(3)* %5139, align 4, !tbaa !5
  %5141 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 26), align 8, !tbaa !5
  %5142 = fmul contract float %5140, %5141
  %5143 = fsub contract float %5138, %5142
  store float %5143, float addrspace(3)* %5024, align 8, !tbaa !5
  %5144 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %5145 = load float, float addrspace(3)* %5144, align 16, !tbaa !5
  %5146 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 26), align 8, !tbaa !5
  %5147 = fmul contract float %5145, %5146
  %5148 = fsub contract float %5143, %5147
  store float %5148, float addrspace(3)* %5024, align 8, !tbaa !5
  %5149 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %5150 = load float, float addrspace(3)* %5149, align 4, !tbaa !5
  %5151 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 26), align 8, !tbaa !5
  %5152 = fmul contract float %5150, %5151
  %5153 = fsub contract float %5148, %5152
  store float %5153, float addrspace(3)* %5024, align 8, !tbaa !5
  %5154 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 26), align 8, !tbaa !5
  %5155 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 26
  %5156 = fdiv contract float %5153, %5154
  store float %5156, float addrspace(3)* %5155, align 8, !tbaa !5
  %5157 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 27
  %5158 = load float, float addrspace(3)* %5157, align 4, !tbaa !5
  %5159 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 27), align 4, !tbaa !5
  %5160 = fmul contract float %3323, %5159
  %5161 = fsub contract float %5158, %5160
  store float %5161, float addrspace(3)* %5157, align 4, !tbaa !5
  %5162 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %5163 = load float, float addrspace(3)* %5162, align 4, !tbaa !5
  %5164 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 27), align 4, !tbaa !5
  %5165 = fmul contract float %5163, %5164
  %5166 = fsub contract float %5161, %5165
  store float %5166, float addrspace(3)* %5157, align 4, !tbaa !5
  %5167 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %5168 = load float, float addrspace(3)* %5167, align 8, !tbaa !5
  %5169 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 27), align 4, !tbaa !5
  %5170 = fmul contract float %5168, %5169
  %5171 = fsub contract float %5166, %5170
  store float %5171, float addrspace(3)* %5157, align 4, !tbaa !5
  %5172 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %5173 = load float, float addrspace(3)* %5172, align 4, !tbaa !5
  %5174 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 27), align 4, !tbaa !5
  %5175 = fmul contract float %5173, %5174
  %5176 = fsub contract float %5171, %5175
  store float %5176, float addrspace(3)* %5157, align 4, !tbaa !5
  %5177 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %5178 = load float, float addrspace(3)* %5177, align 16, !tbaa !5
  %5179 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 27), align 4, !tbaa !5
  %5180 = fmul contract float %5178, %5179
  %5181 = fsub contract float %5176, %5180
  store float %5181, float addrspace(3)* %5157, align 4, !tbaa !5
  %5182 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %5183 = load float, float addrspace(3)* %5182, align 4, !tbaa !5
  %5184 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 27), align 4, !tbaa !5
  %5185 = fmul contract float %5183, %5184
  %5186 = fsub contract float %5181, %5185
  store float %5186, float addrspace(3)* %5157, align 4, !tbaa !5
  %5187 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %5188 = load float, float addrspace(3)* %5187, align 8, !tbaa !5
  %5189 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 27), align 4, !tbaa !5
  %5190 = fmul contract float %5188, %5189
  %5191 = fsub contract float %5186, %5190
  store float %5191, float addrspace(3)* %5157, align 4, !tbaa !5
  %5192 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %5193 = load float, float addrspace(3)* %5192, align 4, !tbaa !5
  %5194 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 27), align 4, !tbaa !5
  %5195 = fmul contract float %5193, %5194
  %5196 = fsub contract float %5191, %5195
  store float %5196, float addrspace(3)* %5157, align 4, !tbaa !5
  %5197 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %5198 = load float, float addrspace(3)* %5197, align 16, !tbaa !5
  %5199 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 27), align 4, !tbaa !5
  %5200 = fmul contract float %5198, %5199
  %5201 = fsub contract float %5196, %5200
  store float %5201, float addrspace(3)* %5157, align 4, !tbaa !5
  %5202 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %5203 = load float, float addrspace(3)* %5202, align 4, !tbaa !5
  %5204 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 27), align 4, !tbaa !5
  %5205 = fmul contract float %5203, %5204
  %5206 = fsub contract float %5201, %5205
  store float %5206, float addrspace(3)* %5157, align 4, !tbaa !5
  %5207 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %5208 = load float, float addrspace(3)* %5207, align 8, !tbaa !5
  %5209 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 27), align 4, !tbaa !5
  %5210 = fmul contract float %5208, %5209
  %5211 = fsub contract float %5206, %5210
  store float %5211, float addrspace(3)* %5157, align 4, !tbaa !5
  %5212 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %5213 = load float, float addrspace(3)* %5212, align 4, !tbaa !5
  %5214 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 27), align 4, !tbaa !5
  %5215 = fmul contract float %5213, %5214
  %5216 = fsub contract float %5211, %5215
  store float %5216, float addrspace(3)* %5157, align 4, !tbaa !5
  %5217 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %5218 = load float, float addrspace(3)* %5217, align 16, !tbaa !5
  %5219 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 27), align 4, !tbaa !5
  %5220 = fmul contract float %5218, %5219
  %5221 = fsub contract float %5216, %5220
  store float %5221, float addrspace(3)* %5157, align 4, !tbaa !5
  %5222 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %5223 = load float, float addrspace(3)* %5222, align 4, !tbaa !5
  %5224 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 27), align 4, !tbaa !5
  %5225 = fmul contract float %5223, %5224
  %5226 = fsub contract float %5221, %5225
  store float %5226, float addrspace(3)* %5157, align 4, !tbaa !5
  %5227 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %5228 = load float, float addrspace(3)* %5227, align 8, !tbaa !5
  %5229 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 27), align 4, !tbaa !5
  %5230 = fmul contract float %5228, %5229
  %5231 = fsub contract float %5226, %5230
  store float %5231, float addrspace(3)* %5157, align 4, !tbaa !5
  %5232 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %5233 = load float, float addrspace(3)* %5232, align 4, !tbaa !5
  %5234 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 27), align 4, !tbaa !5
  %5235 = fmul contract float %5233, %5234
  %5236 = fsub contract float %5231, %5235
  store float %5236, float addrspace(3)* %5157, align 4, !tbaa !5
  %5237 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %5238 = load float, float addrspace(3)* %5237, align 16, !tbaa !5
  %5239 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 27), align 4, !tbaa !5
  %5240 = fmul contract float %5238, %5239
  %5241 = fsub contract float %5236, %5240
  store float %5241, float addrspace(3)* %5157, align 4, !tbaa !5
  %5242 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %5243 = load float, float addrspace(3)* %5242, align 4, !tbaa !5
  %5244 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 27), align 4, !tbaa !5
  %5245 = fmul contract float %5243, %5244
  %5246 = fsub contract float %5241, %5245
  store float %5246, float addrspace(3)* %5157, align 4, !tbaa !5
  %5247 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %5248 = load float, float addrspace(3)* %5247, align 8, !tbaa !5
  %5249 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 27), align 4, !tbaa !5
  %5250 = fmul contract float %5248, %5249
  %5251 = fsub contract float %5246, %5250
  store float %5251, float addrspace(3)* %5157, align 4, !tbaa !5
  %5252 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %5253 = load float, float addrspace(3)* %5252, align 4, !tbaa !5
  %5254 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 27), align 4, !tbaa !5
  %5255 = fmul contract float %5253, %5254
  %5256 = fsub contract float %5251, %5255
  store float %5256, float addrspace(3)* %5157, align 4, !tbaa !5
  %5257 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %5258 = load float, float addrspace(3)* %5257, align 16, !tbaa !5
  %5259 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 27), align 4, !tbaa !5
  %5260 = fmul contract float %5258, %5259
  %5261 = fsub contract float %5256, %5260
  store float %5261, float addrspace(3)* %5157, align 4, !tbaa !5
  %5262 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %5263 = load float, float addrspace(3)* %5262, align 4, !tbaa !5
  %5264 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 27), align 4, !tbaa !5
  %5265 = fmul contract float %5263, %5264
  %5266 = fsub contract float %5261, %5265
  store float %5266, float addrspace(3)* %5157, align 4, !tbaa !5
  %5267 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %5268 = load float, float addrspace(3)* %5267, align 8, !tbaa !5
  %5269 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 27), align 4, !tbaa !5
  %5270 = fmul contract float %5268, %5269
  %5271 = fsub contract float %5266, %5270
  store float %5271, float addrspace(3)* %5157, align 4, !tbaa !5
  %5272 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %5273 = load float, float addrspace(3)* %5272, align 4, !tbaa !5
  %5274 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 27), align 4, !tbaa !5
  %5275 = fmul contract float %5273, %5274
  %5276 = fsub contract float %5271, %5275
  store float %5276, float addrspace(3)* %5157, align 4, !tbaa !5
  %5277 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %5278 = load float, float addrspace(3)* %5277, align 16, !tbaa !5
  %5279 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 27), align 4, !tbaa !5
  %5280 = fmul contract float %5278, %5279
  %5281 = fsub contract float %5276, %5280
  store float %5281, float addrspace(3)* %5157, align 4, !tbaa !5
  %5282 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %5283 = load float, float addrspace(3)* %5282, align 4, !tbaa !5
  %5284 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 27), align 4, !tbaa !5
  %5285 = fmul contract float %5283, %5284
  %5286 = fsub contract float %5281, %5285
  store float %5286, float addrspace(3)* %5157, align 4, !tbaa !5
  %5287 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 26
  %5288 = load float, float addrspace(3)* %5287, align 8, !tbaa !5
  %5289 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 27), align 4, !tbaa !5
  %5290 = fmul contract float %5288, %5289
  %5291 = fsub contract float %5286, %5290
  store float %5291, float addrspace(3)* %5157, align 4, !tbaa !5
  %5292 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 27), align 4, !tbaa !5
  %5293 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 27
  %5294 = fdiv contract float %5291, %5292
  store float %5294, float addrspace(3)* %5293, align 4, !tbaa !5
  %5295 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 28
  %5296 = load float, float addrspace(3)* %5295, align 16, !tbaa !5
  %5297 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 28), align 16, !tbaa !5
  %5298 = fmul contract float %3323, %5297
  %5299 = fsub contract float %5296, %5298
  store float %5299, float addrspace(3)* %5295, align 16, !tbaa !5
  %5300 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %5301 = load float, float addrspace(3)* %5300, align 4, !tbaa !5
  %5302 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 28), align 16, !tbaa !5
  %5303 = fmul contract float %5301, %5302
  %5304 = fsub contract float %5299, %5303
  store float %5304, float addrspace(3)* %5295, align 16, !tbaa !5
  %5305 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %5306 = load float, float addrspace(3)* %5305, align 8, !tbaa !5
  %5307 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 28), align 16, !tbaa !5
  %5308 = fmul contract float %5306, %5307
  %5309 = fsub contract float %5304, %5308
  store float %5309, float addrspace(3)* %5295, align 16, !tbaa !5
  %5310 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %5311 = load float, float addrspace(3)* %5310, align 4, !tbaa !5
  %5312 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 28), align 16, !tbaa !5
  %5313 = fmul contract float %5311, %5312
  %5314 = fsub contract float %5309, %5313
  store float %5314, float addrspace(3)* %5295, align 16, !tbaa !5
  %5315 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %5316 = load float, float addrspace(3)* %5315, align 16, !tbaa !5
  %5317 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 28), align 16, !tbaa !5
  %5318 = fmul contract float %5316, %5317
  %5319 = fsub contract float %5314, %5318
  store float %5319, float addrspace(3)* %5295, align 16, !tbaa !5
  %5320 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %5321 = load float, float addrspace(3)* %5320, align 4, !tbaa !5
  %5322 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 28), align 16, !tbaa !5
  %5323 = fmul contract float %5321, %5322
  %5324 = fsub contract float %5319, %5323
  store float %5324, float addrspace(3)* %5295, align 16, !tbaa !5
  %5325 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %5326 = load float, float addrspace(3)* %5325, align 8, !tbaa !5
  %5327 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 28), align 16, !tbaa !5
  %5328 = fmul contract float %5326, %5327
  %5329 = fsub contract float %5324, %5328
  store float %5329, float addrspace(3)* %5295, align 16, !tbaa !5
  %5330 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %5331 = load float, float addrspace(3)* %5330, align 4, !tbaa !5
  %5332 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 28), align 16, !tbaa !5
  %5333 = fmul contract float %5331, %5332
  %5334 = fsub contract float %5329, %5333
  store float %5334, float addrspace(3)* %5295, align 16, !tbaa !5
  %5335 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %5336 = load float, float addrspace(3)* %5335, align 16, !tbaa !5
  %5337 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 28), align 16, !tbaa !5
  %5338 = fmul contract float %5336, %5337
  %5339 = fsub contract float %5334, %5338
  store float %5339, float addrspace(3)* %5295, align 16, !tbaa !5
  %5340 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %5341 = load float, float addrspace(3)* %5340, align 4, !tbaa !5
  %5342 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 28), align 16, !tbaa !5
  %5343 = fmul contract float %5341, %5342
  %5344 = fsub contract float %5339, %5343
  store float %5344, float addrspace(3)* %5295, align 16, !tbaa !5
  %5345 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %5346 = load float, float addrspace(3)* %5345, align 8, !tbaa !5
  %5347 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 28), align 16, !tbaa !5
  %5348 = fmul contract float %5346, %5347
  %5349 = fsub contract float %5344, %5348
  store float %5349, float addrspace(3)* %5295, align 16, !tbaa !5
  %5350 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %5351 = load float, float addrspace(3)* %5350, align 4, !tbaa !5
  %5352 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 28), align 16, !tbaa !5
  %5353 = fmul contract float %5351, %5352
  %5354 = fsub contract float %5349, %5353
  store float %5354, float addrspace(3)* %5295, align 16, !tbaa !5
  %5355 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %5356 = load float, float addrspace(3)* %5355, align 16, !tbaa !5
  %5357 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 28), align 16, !tbaa !5
  %5358 = fmul contract float %5356, %5357
  %5359 = fsub contract float %5354, %5358
  store float %5359, float addrspace(3)* %5295, align 16, !tbaa !5
  %5360 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %5361 = load float, float addrspace(3)* %5360, align 4, !tbaa !5
  %5362 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 28), align 16, !tbaa !5
  %5363 = fmul contract float %5361, %5362
  %5364 = fsub contract float %5359, %5363
  store float %5364, float addrspace(3)* %5295, align 16, !tbaa !5
  %5365 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %5366 = load float, float addrspace(3)* %5365, align 8, !tbaa !5
  %5367 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 28), align 16, !tbaa !5
  %5368 = fmul contract float %5366, %5367
  %5369 = fsub contract float %5364, %5368
  store float %5369, float addrspace(3)* %5295, align 16, !tbaa !5
  %5370 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %5371 = load float, float addrspace(3)* %5370, align 4, !tbaa !5
  %5372 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 28), align 16, !tbaa !5
  %5373 = fmul contract float %5371, %5372
  %5374 = fsub contract float %5369, %5373
  store float %5374, float addrspace(3)* %5295, align 16, !tbaa !5
  %5375 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %5376 = load float, float addrspace(3)* %5375, align 16, !tbaa !5
  %5377 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 28), align 16, !tbaa !5
  %5378 = fmul contract float %5376, %5377
  %5379 = fsub contract float %5374, %5378
  store float %5379, float addrspace(3)* %5295, align 16, !tbaa !5
  %5380 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %5381 = load float, float addrspace(3)* %5380, align 4, !tbaa !5
  %5382 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 28), align 16, !tbaa !5
  %5383 = fmul contract float %5381, %5382
  %5384 = fsub contract float %5379, %5383
  store float %5384, float addrspace(3)* %5295, align 16, !tbaa !5
  %5385 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %5386 = load float, float addrspace(3)* %5385, align 8, !tbaa !5
  %5387 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 28), align 16, !tbaa !5
  %5388 = fmul contract float %5386, %5387
  %5389 = fsub contract float %5384, %5388
  store float %5389, float addrspace(3)* %5295, align 16, !tbaa !5
  %5390 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %5391 = load float, float addrspace(3)* %5390, align 4, !tbaa !5
  %5392 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 28), align 16, !tbaa !5
  %5393 = fmul contract float %5391, %5392
  %5394 = fsub contract float %5389, %5393
  store float %5394, float addrspace(3)* %5295, align 16, !tbaa !5
  %5395 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %5396 = load float, float addrspace(3)* %5395, align 16, !tbaa !5
  %5397 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 28), align 16, !tbaa !5
  %5398 = fmul contract float %5396, %5397
  %5399 = fsub contract float %5394, %5398
  store float %5399, float addrspace(3)* %5295, align 16, !tbaa !5
  %5400 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %5401 = load float, float addrspace(3)* %5400, align 4, !tbaa !5
  %5402 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 28), align 16, !tbaa !5
  %5403 = fmul contract float %5401, %5402
  %5404 = fsub contract float %5399, %5403
  store float %5404, float addrspace(3)* %5295, align 16, !tbaa !5
  %5405 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %5406 = load float, float addrspace(3)* %5405, align 8, !tbaa !5
  %5407 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 28), align 16, !tbaa !5
  %5408 = fmul contract float %5406, %5407
  %5409 = fsub contract float %5404, %5408
  store float %5409, float addrspace(3)* %5295, align 16, !tbaa !5
  %5410 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %5411 = load float, float addrspace(3)* %5410, align 4, !tbaa !5
  %5412 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 28), align 16, !tbaa !5
  %5413 = fmul contract float %5411, %5412
  %5414 = fsub contract float %5409, %5413
  store float %5414, float addrspace(3)* %5295, align 16, !tbaa !5
  %5415 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %5416 = load float, float addrspace(3)* %5415, align 16, !tbaa !5
  %5417 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 28), align 16, !tbaa !5
  %5418 = fmul contract float %5416, %5417
  %5419 = fsub contract float %5414, %5418
  store float %5419, float addrspace(3)* %5295, align 16, !tbaa !5
  %5420 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %5421 = load float, float addrspace(3)* %5420, align 4, !tbaa !5
  %5422 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 28), align 16, !tbaa !5
  %5423 = fmul contract float %5421, %5422
  %5424 = fsub contract float %5419, %5423
  store float %5424, float addrspace(3)* %5295, align 16, !tbaa !5
  %5425 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 26
  %5426 = load float, float addrspace(3)* %5425, align 8, !tbaa !5
  %5427 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 28), align 16, !tbaa !5
  %5428 = fmul contract float %5426, %5427
  %5429 = fsub contract float %5424, %5428
  store float %5429, float addrspace(3)* %5295, align 16, !tbaa !5
  %5430 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 27
  %5431 = load float, float addrspace(3)* %5430, align 4, !tbaa !5
  %5432 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 28), align 16, !tbaa !5
  %5433 = fmul contract float %5431, %5432
  %5434 = fsub contract float %5429, %5433
  store float %5434, float addrspace(3)* %5295, align 16, !tbaa !5
  %5435 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 28), align 16, !tbaa !5
  %5436 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 28
  %5437 = fdiv contract float %5434, %5435
  store float %5437, float addrspace(3)* %5436, align 16, !tbaa !5
  %5438 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 29
  %5439 = load float, float addrspace(3)* %5438, align 4, !tbaa !5
  %5440 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 29), align 4, !tbaa !5
  %5441 = fmul contract float %3323, %5440
  %5442 = fsub contract float %5439, %5441
  store float %5442, float addrspace(3)* %5438, align 4, !tbaa !5
  %5443 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %5444 = load float, float addrspace(3)* %5443, align 4, !tbaa !5
  %5445 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 29), align 4, !tbaa !5
  %5446 = fmul contract float %5444, %5445
  %5447 = fsub contract float %5442, %5446
  store float %5447, float addrspace(3)* %5438, align 4, !tbaa !5
  %5448 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %5449 = load float, float addrspace(3)* %5448, align 8, !tbaa !5
  %5450 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 29), align 4, !tbaa !5
  %5451 = fmul contract float %5449, %5450
  %5452 = fsub contract float %5447, %5451
  store float %5452, float addrspace(3)* %5438, align 4, !tbaa !5
  %5453 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %5454 = load float, float addrspace(3)* %5453, align 4, !tbaa !5
  %5455 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 29), align 4, !tbaa !5
  %5456 = fmul contract float %5454, %5455
  %5457 = fsub contract float %5452, %5456
  store float %5457, float addrspace(3)* %5438, align 4, !tbaa !5
  %5458 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %5459 = load float, float addrspace(3)* %5458, align 16, !tbaa !5
  %5460 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 29), align 4, !tbaa !5
  %5461 = fmul contract float %5459, %5460
  %5462 = fsub contract float %5457, %5461
  store float %5462, float addrspace(3)* %5438, align 4, !tbaa !5
  %5463 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %5464 = load float, float addrspace(3)* %5463, align 4, !tbaa !5
  %5465 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 29), align 4, !tbaa !5
  %5466 = fmul contract float %5464, %5465
  %5467 = fsub contract float %5462, %5466
  store float %5467, float addrspace(3)* %5438, align 4, !tbaa !5
  %5468 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %5469 = load float, float addrspace(3)* %5468, align 8, !tbaa !5
  %5470 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 29), align 4, !tbaa !5
  %5471 = fmul contract float %5469, %5470
  %5472 = fsub contract float %5467, %5471
  store float %5472, float addrspace(3)* %5438, align 4, !tbaa !5
  %5473 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %5474 = load float, float addrspace(3)* %5473, align 4, !tbaa !5
  %5475 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 29), align 4, !tbaa !5
  %5476 = fmul contract float %5474, %5475
  %5477 = fsub contract float %5472, %5476
  store float %5477, float addrspace(3)* %5438, align 4, !tbaa !5
  %5478 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %5479 = load float, float addrspace(3)* %5478, align 16, !tbaa !5
  %5480 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 29), align 4, !tbaa !5
  %5481 = fmul contract float %5479, %5480
  %5482 = fsub contract float %5477, %5481
  store float %5482, float addrspace(3)* %5438, align 4, !tbaa !5
  %5483 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %5484 = load float, float addrspace(3)* %5483, align 4, !tbaa !5
  %5485 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 29), align 4, !tbaa !5
  %5486 = fmul contract float %5484, %5485
  %5487 = fsub contract float %5482, %5486
  store float %5487, float addrspace(3)* %5438, align 4, !tbaa !5
  %5488 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %5489 = load float, float addrspace(3)* %5488, align 8, !tbaa !5
  %5490 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 29), align 4, !tbaa !5
  %5491 = fmul contract float %5489, %5490
  %5492 = fsub contract float %5487, %5491
  store float %5492, float addrspace(3)* %5438, align 4, !tbaa !5
  %5493 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %5494 = load float, float addrspace(3)* %5493, align 4, !tbaa !5
  %5495 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 29), align 4, !tbaa !5
  %5496 = fmul contract float %5494, %5495
  %5497 = fsub contract float %5492, %5496
  store float %5497, float addrspace(3)* %5438, align 4, !tbaa !5
  %5498 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %5499 = load float, float addrspace(3)* %5498, align 16, !tbaa !5
  %5500 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 29), align 4, !tbaa !5
  %5501 = fmul contract float %5499, %5500
  %5502 = fsub contract float %5497, %5501
  store float %5502, float addrspace(3)* %5438, align 4, !tbaa !5
  %5503 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %5504 = load float, float addrspace(3)* %5503, align 4, !tbaa !5
  %5505 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 29), align 4, !tbaa !5
  %5506 = fmul contract float %5504, %5505
  %5507 = fsub contract float %5502, %5506
  store float %5507, float addrspace(3)* %5438, align 4, !tbaa !5
  %5508 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %5509 = load float, float addrspace(3)* %5508, align 8, !tbaa !5
  %5510 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 29), align 4, !tbaa !5
  %5511 = fmul contract float %5509, %5510
  %5512 = fsub contract float %5507, %5511
  store float %5512, float addrspace(3)* %5438, align 4, !tbaa !5
  %5513 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %5514 = load float, float addrspace(3)* %5513, align 4, !tbaa !5
  %5515 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 29), align 4, !tbaa !5
  %5516 = fmul contract float %5514, %5515
  %5517 = fsub contract float %5512, %5516
  store float %5517, float addrspace(3)* %5438, align 4, !tbaa !5
  %5518 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %5519 = load float, float addrspace(3)* %5518, align 16, !tbaa !5
  %5520 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 29), align 4, !tbaa !5
  %5521 = fmul contract float %5519, %5520
  %5522 = fsub contract float %5517, %5521
  store float %5522, float addrspace(3)* %5438, align 4, !tbaa !5
  %5523 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %5524 = load float, float addrspace(3)* %5523, align 4, !tbaa !5
  %5525 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 29), align 4, !tbaa !5
  %5526 = fmul contract float %5524, %5525
  %5527 = fsub contract float %5522, %5526
  store float %5527, float addrspace(3)* %5438, align 4, !tbaa !5
  %5528 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %5529 = load float, float addrspace(3)* %5528, align 8, !tbaa !5
  %5530 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 29), align 4, !tbaa !5
  %5531 = fmul contract float %5529, %5530
  %5532 = fsub contract float %5527, %5531
  store float %5532, float addrspace(3)* %5438, align 4, !tbaa !5
  %5533 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %5534 = load float, float addrspace(3)* %5533, align 4, !tbaa !5
  %5535 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 29), align 4, !tbaa !5
  %5536 = fmul contract float %5534, %5535
  %5537 = fsub contract float %5532, %5536
  store float %5537, float addrspace(3)* %5438, align 4, !tbaa !5
  %5538 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %5539 = load float, float addrspace(3)* %5538, align 16, !tbaa !5
  %5540 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 29), align 4, !tbaa !5
  %5541 = fmul contract float %5539, %5540
  %5542 = fsub contract float %5537, %5541
  store float %5542, float addrspace(3)* %5438, align 4, !tbaa !5
  %5543 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %5544 = load float, float addrspace(3)* %5543, align 4, !tbaa !5
  %5545 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 29), align 4, !tbaa !5
  %5546 = fmul contract float %5544, %5545
  %5547 = fsub contract float %5542, %5546
  store float %5547, float addrspace(3)* %5438, align 4, !tbaa !5
  %5548 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %5549 = load float, float addrspace(3)* %5548, align 8, !tbaa !5
  %5550 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 29), align 4, !tbaa !5
  %5551 = fmul contract float %5549, %5550
  %5552 = fsub contract float %5547, %5551
  store float %5552, float addrspace(3)* %5438, align 4, !tbaa !5
  %5553 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %5554 = load float, float addrspace(3)* %5553, align 4, !tbaa !5
  %5555 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 29), align 4, !tbaa !5
  %5556 = fmul contract float %5554, %5555
  %5557 = fsub contract float %5552, %5556
  store float %5557, float addrspace(3)* %5438, align 4, !tbaa !5
  %5558 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %5559 = load float, float addrspace(3)* %5558, align 16, !tbaa !5
  %5560 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 29), align 4, !tbaa !5
  %5561 = fmul contract float %5559, %5560
  %5562 = fsub contract float %5557, %5561
  store float %5562, float addrspace(3)* %5438, align 4, !tbaa !5
  %5563 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %5564 = load float, float addrspace(3)* %5563, align 4, !tbaa !5
  %5565 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 29), align 4, !tbaa !5
  %5566 = fmul contract float %5564, %5565
  %5567 = fsub contract float %5562, %5566
  store float %5567, float addrspace(3)* %5438, align 4, !tbaa !5
  %5568 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 26
  %5569 = load float, float addrspace(3)* %5568, align 8, !tbaa !5
  %5570 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 29), align 4, !tbaa !5
  %5571 = fmul contract float %5569, %5570
  %5572 = fsub contract float %5567, %5571
  store float %5572, float addrspace(3)* %5438, align 4, !tbaa !5
  %5573 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 27
  %5574 = load float, float addrspace(3)* %5573, align 4, !tbaa !5
  %5575 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 29), align 4, !tbaa !5
  %5576 = fmul contract float %5574, %5575
  %5577 = fsub contract float %5572, %5576
  store float %5577, float addrspace(3)* %5438, align 4, !tbaa !5
  %5578 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 28
  %5579 = load float, float addrspace(3)* %5578, align 16, !tbaa !5
  %5580 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 29), align 4, !tbaa !5
  %5581 = fmul contract float %5579, %5580
  %5582 = fsub contract float %5577, %5581
  store float %5582, float addrspace(3)* %5438, align 4, !tbaa !5
  %5583 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 29), align 4, !tbaa !5
  %5584 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 29
  %5585 = fdiv contract float %5582, %5583
  store float %5585, float addrspace(3)* %5584, align 4, !tbaa !5
  %5586 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 30
  %5587 = load float, float addrspace(3)* %5586, align 8, !tbaa !5
  %5588 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 30), align 8, !tbaa !5
  %5589 = fmul contract float %3323, %5588
  %5590 = fsub contract float %5587, %5589
  store float %5590, float addrspace(3)* %5586, align 8, !tbaa !5
  %5591 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %5592 = load float, float addrspace(3)* %5591, align 4, !tbaa !5
  %5593 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 30), align 8, !tbaa !5
  %5594 = fmul contract float %5592, %5593
  %5595 = fsub contract float %5590, %5594
  store float %5595, float addrspace(3)* %5586, align 8, !tbaa !5
  %5596 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %5597 = load float, float addrspace(3)* %5596, align 8, !tbaa !5
  %5598 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 30), align 8, !tbaa !5
  %5599 = fmul contract float %5597, %5598
  %5600 = fsub contract float %5595, %5599
  store float %5600, float addrspace(3)* %5586, align 8, !tbaa !5
  %5601 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %5602 = load float, float addrspace(3)* %5601, align 4, !tbaa !5
  %5603 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 30), align 8, !tbaa !5
  %5604 = fmul contract float %5602, %5603
  %5605 = fsub contract float %5600, %5604
  store float %5605, float addrspace(3)* %5586, align 8, !tbaa !5
  %5606 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %5607 = load float, float addrspace(3)* %5606, align 16, !tbaa !5
  %5608 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 30), align 8, !tbaa !5
  %5609 = fmul contract float %5607, %5608
  %5610 = fsub contract float %5605, %5609
  store float %5610, float addrspace(3)* %5586, align 8, !tbaa !5
  %5611 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %5612 = load float, float addrspace(3)* %5611, align 4, !tbaa !5
  %5613 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 30), align 8, !tbaa !5
  %5614 = fmul contract float %5612, %5613
  %5615 = fsub contract float %5610, %5614
  store float %5615, float addrspace(3)* %5586, align 8, !tbaa !5
  %5616 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %5617 = load float, float addrspace(3)* %5616, align 8, !tbaa !5
  %5618 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 30), align 8, !tbaa !5
  %5619 = fmul contract float %5617, %5618
  %5620 = fsub contract float %5615, %5619
  store float %5620, float addrspace(3)* %5586, align 8, !tbaa !5
  %5621 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %5622 = load float, float addrspace(3)* %5621, align 4, !tbaa !5
  %5623 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 30), align 8, !tbaa !5
  %5624 = fmul contract float %5622, %5623
  %5625 = fsub contract float %5620, %5624
  store float %5625, float addrspace(3)* %5586, align 8, !tbaa !5
  %5626 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %5627 = load float, float addrspace(3)* %5626, align 16, !tbaa !5
  %5628 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 30), align 8, !tbaa !5
  %5629 = fmul contract float %5627, %5628
  %5630 = fsub contract float %5625, %5629
  store float %5630, float addrspace(3)* %5586, align 8, !tbaa !5
  %5631 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %5632 = load float, float addrspace(3)* %5631, align 4, !tbaa !5
  %5633 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 30), align 8, !tbaa !5
  %5634 = fmul contract float %5632, %5633
  %5635 = fsub contract float %5630, %5634
  store float %5635, float addrspace(3)* %5586, align 8, !tbaa !5
  %5636 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %5637 = load float, float addrspace(3)* %5636, align 8, !tbaa !5
  %5638 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 30), align 8, !tbaa !5
  %5639 = fmul contract float %5637, %5638
  %5640 = fsub contract float %5635, %5639
  store float %5640, float addrspace(3)* %5586, align 8, !tbaa !5
  %5641 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %5642 = load float, float addrspace(3)* %5641, align 4, !tbaa !5
  %5643 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 30), align 8, !tbaa !5
  %5644 = fmul contract float %5642, %5643
  %5645 = fsub contract float %5640, %5644
  store float %5645, float addrspace(3)* %5586, align 8, !tbaa !5
  %5646 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %5647 = load float, float addrspace(3)* %5646, align 16, !tbaa !5
  %5648 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 30), align 8, !tbaa !5
  %5649 = fmul contract float %5647, %5648
  %5650 = fsub contract float %5645, %5649
  store float %5650, float addrspace(3)* %5586, align 8, !tbaa !5
  %5651 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %5652 = load float, float addrspace(3)* %5651, align 4, !tbaa !5
  %5653 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 30), align 8, !tbaa !5
  %5654 = fmul contract float %5652, %5653
  %5655 = fsub contract float %5650, %5654
  store float %5655, float addrspace(3)* %5586, align 8, !tbaa !5
  %5656 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %5657 = load float, float addrspace(3)* %5656, align 8, !tbaa !5
  %5658 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 30), align 8, !tbaa !5
  %5659 = fmul contract float %5657, %5658
  %5660 = fsub contract float %5655, %5659
  store float %5660, float addrspace(3)* %5586, align 8, !tbaa !5
  %5661 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %5662 = load float, float addrspace(3)* %5661, align 4, !tbaa !5
  %5663 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 30), align 8, !tbaa !5
  %5664 = fmul contract float %5662, %5663
  %5665 = fsub contract float %5660, %5664
  store float %5665, float addrspace(3)* %5586, align 8, !tbaa !5
  %5666 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %5667 = load float, float addrspace(3)* %5666, align 16, !tbaa !5
  %5668 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 30), align 8, !tbaa !5
  %5669 = fmul contract float %5667, %5668
  %5670 = fsub contract float %5665, %5669
  store float %5670, float addrspace(3)* %5586, align 8, !tbaa !5
  %5671 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %5672 = load float, float addrspace(3)* %5671, align 4, !tbaa !5
  %5673 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 30), align 8, !tbaa !5
  %5674 = fmul contract float %5672, %5673
  %5675 = fsub contract float %5670, %5674
  store float %5675, float addrspace(3)* %5586, align 8, !tbaa !5
  %5676 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %5677 = load float, float addrspace(3)* %5676, align 8, !tbaa !5
  %5678 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 30), align 8, !tbaa !5
  %5679 = fmul contract float %5677, %5678
  %5680 = fsub contract float %5675, %5679
  store float %5680, float addrspace(3)* %5586, align 8, !tbaa !5
  %5681 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %5682 = load float, float addrspace(3)* %5681, align 4, !tbaa !5
  %5683 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 30), align 8, !tbaa !5
  %5684 = fmul contract float %5682, %5683
  %5685 = fsub contract float %5680, %5684
  store float %5685, float addrspace(3)* %5586, align 8, !tbaa !5
  %5686 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %5687 = load float, float addrspace(3)* %5686, align 16, !tbaa !5
  %5688 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 30), align 8, !tbaa !5
  %5689 = fmul contract float %5687, %5688
  %5690 = fsub contract float %5685, %5689
  store float %5690, float addrspace(3)* %5586, align 8, !tbaa !5
  %5691 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %5692 = load float, float addrspace(3)* %5691, align 4, !tbaa !5
  %5693 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 30), align 8, !tbaa !5
  %5694 = fmul contract float %5692, %5693
  %5695 = fsub contract float %5690, %5694
  store float %5695, float addrspace(3)* %5586, align 8, !tbaa !5
  %5696 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %5697 = load float, float addrspace(3)* %5696, align 8, !tbaa !5
  %5698 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 30), align 8, !tbaa !5
  %5699 = fmul contract float %5697, %5698
  %5700 = fsub contract float %5695, %5699
  store float %5700, float addrspace(3)* %5586, align 8, !tbaa !5
  %5701 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %5702 = load float, float addrspace(3)* %5701, align 4, !tbaa !5
  %5703 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 30), align 8, !tbaa !5
  %5704 = fmul contract float %5702, %5703
  %5705 = fsub contract float %5700, %5704
  store float %5705, float addrspace(3)* %5586, align 8, !tbaa !5
  %5706 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %5707 = load float, float addrspace(3)* %5706, align 16, !tbaa !5
  %5708 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 30), align 8, !tbaa !5
  %5709 = fmul contract float %5707, %5708
  %5710 = fsub contract float %5705, %5709
  store float %5710, float addrspace(3)* %5586, align 8, !tbaa !5
  %5711 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %5712 = load float, float addrspace(3)* %5711, align 4, !tbaa !5
  %5713 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 30), align 8, !tbaa !5
  %5714 = fmul contract float %5712, %5713
  %5715 = fsub contract float %5710, %5714
  store float %5715, float addrspace(3)* %5586, align 8, !tbaa !5
  %5716 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 26
  %5717 = load float, float addrspace(3)* %5716, align 8, !tbaa !5
  %5718 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 30), align 8, !tbaa !5
  %5719 = fmul contract float %5717, %5718
  %5720 = fsub contract float %5715, %5719
  store float %5720, float addrspace(3)* %5586, align 8, !tbaa !5
  %5721 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 27
  %5722 = load float, float addrspace(3)* %5721, align 4, !tbaa !5
  %5723 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 30), align 8, !tbaa !5
  %5724 = fmul contract float %5722, %5723
  %5725 = fsub contract float %5720, %5724
  store float %5725, float addrspace(3)* %5586, align 8, !tbaa !5
  %5726 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 28
  %5727 = load float, float addrspace(3)* %5726, align 16, !tbaa !5
  %5728 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 30), align 8, !tbaa !5
  %5729 = fmul contract float %5727, %5728
  %5730 = fsub contract float %5725, %5729
  store float %5730, float addrspace(3)* %5586, align 8, !tbaa !5
  %5731 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 29
  %5732 = load float, float addrspace(3)* %5731, align 4, !tbaa !5
  %5733 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 30), align 8, !tbaa !5
  %5734 = fmul contract float %5732, %5733
  %5735 = fsub contract float %5730, %5734
  store float %5735, float addrspace(3)* %5586, align 8, !tbaa !5
  %5736 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 30), align 8, !tbaa !5
  %5737 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 30
  %5738 = fdiv contract float %5735, %5736
  store float %5738, float addrspace(3)* %5737, align 8, !tbaa !5
  %5739 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 31
  %5740 = load float, float addrspace(3)* %5739, align 4, !tbaa !5
  %5741 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 0, i32 31), align 4, !tbaa !5
  %5742 = fmul contract float %3323, %5741
  %5743 = fsub contract float %5740, %5742
  store float %5743, float addrspace(3)* %5739, align 4, !tbaa !5
  %5744 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 1
  %5745 = load float, float addrspace(3)* %5744, align 4, !tbaa !5
  %5746 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 1, i32 31), align 4, !tbaa !5
  %5747 = fmul contract float %5745, %5746
  %5748 = fsub contract float %5743, %5747
  store float %5748, float addrspace(3)* %5739, align 4, !tbaa !5
  %5749 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 2
  %5750 = load float, float addrspace(3)* %5749, align 8, !tbaa !5
  %5751 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 2, i32 31), align 4, !tbaa !5
  %5752 = fmul contract float %5750, %5751
  %5753 = fsub contract float %5748, %5752
  store float %5753, float addrspace(3)* %5739, align 4, !tbaa !5
  %5754 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 3
  %5755 = load float, float addrspace(3)* %5754, align 4, !tbaa !5
  %5756 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 3, i32 31), align 4, !tbaa !5
  %5757 = fmul contract float %5755, %5756
  %5758 = fsub contract float %5753, %5757
  store float %5758, float addrspace(3)* %5739, align 4, !tbaa !5
  %5759 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 4
  %5760 = load float, float addrspace(3)* %5759, align 16, !tbaa !5
  %5761 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 4, i32 31), align 4, !tbaa !5
  %5762 = fmul contract float %5760, %5761
  %5763 = fsub contract float %5758, %5762
  store float %5763, float addrspace(3)* %5739, align 4, !tbaa !5
  %5764 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 5
  %5765 = load float, float addrspace(3)* %5764, align 4, !tbaa !5
  %5766 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 5, i32 31), align 4, !tbaa !5
  %5767 = fmul contract float %5765, %5766
  %5768 = fsub contract float %5763, %5767
  store float %5768, float addrspace(3)* %5739, align 4, !tbaa !5
  %5769 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 6
  %5770 = load float, float addrspace(3)* %5769, align 8, !tbaa !5
  %5771 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 6, i32 31), align 4, !tbaa !5
  %5772 = fmul contract float %5770, %5771
  %5773 = fsub contract float %5768, %5772
  store float %5773, float addrspace(3)* %5739, align 4, !tbaa !5
  %5774 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 7
  %5775 = load float, float addrspace(3)* %5774, align 4, !tbaa !5
  %5776 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 7, i32 31), align 4, !tbaa !5
  %5777 = fmul contract float %5775, %5776
  %5778 = fsub contract float %5773, %5777
  store float %5778, float addrspace(3)* %5739, align 4, !tbaa !5
  %5779 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 8
  %5780 = load float, float addrspace(3)* %5779, align 16, !tbaa !5
  %5781 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 8, i32 31), align 4, !tbaa !5
  %5782 = fmul contract float %5780, %5781
  %5783 = fsub contract float %5778, %5782
  store float %5783, float addrspace(3)* %5739, align 4, !tbaa !5
  %5784 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 9
  %5785 = load float, float addrspace(3)* %5784, align 4, !tbaa !5
  %5786 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 9, i32 31), align 4, !tbaa !5
  %5787 = fmul contract float %5785, %5786
  %5788 = fsub contract float %5783, %5787
  store float %5788, float addrspace(3)* %5739, align 4, !tbaa !5
  %5789 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 10
  %5790 = load float, float addrspace(3)* %5789, align 8, !tbaa !5
  %5791 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 10, i32 31), align 4, !tbaa !5
  %5792 = fmul contract float %5790, %5791
  %5793 = fsub contract float %5788, %5792
  store float %5793, float addrspace(3)* %5739, align 4, !tbaa !5
  %5794 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 11
  %5795 = load float, float addrspace(3)* %5794, align 4, !tbaa !5
  %5796 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 11, i32 31), align 4, !tbaa !5
  %5797 = fmul contract float %5795, %5796
  %5798 = fsub contract float %5793, %5797
  store float %5798, float addrspace(3)* %5739, align 4, !tbaa !5
  %5799 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 12
  %5800 = load float, float addrspace(3)* %5799, align 16, !tbaa !5
  %5801 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 12, i32 31), align 4, !tbaa !5
  %5802 = fmul contract float %5800, %5801
  %5803 = fsub contract float %5798, %5802
  store float %5803, float addrspace(3)* %5739, align 4, !tbaa !5
  %5804 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 13
  %5805 = load float, float addrspace(3)* %5804, align 4, !tbaa !5
  %5806 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 13, i32 31), align 4, !tbaa !5
  %5807 = fmul contract float %5805, %5806
  %5808 = fsub contract float %5803, %5807
  store float %5808, float addrspace(3)* %5739, align 4, !tbaa !5
  %5809 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 14
  %5810 = load float, float addrspace(3)* %5809, align 8, !tbaa !5
  %5811 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 14, i32 31), align 4, !tbaa !5
  %5812 = fmul contract float %5810, %5811
  %5813 = fsub contract float %5808, %5812
  store float %5813, float addrspace(3)* %5739, align 4, !tbaa !5
  %5814 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 15
  %5815 = load float, float addrspace(3)* %5814, align 4, !tbaa !5
  %5816 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 15, i32 31), align 4, !tbaa !5
  %5817 = fmul contract float %5815, %5816
  %5818 = fsub contract float %5813, %5817
  store float %5818, float addrspace(3)* %5739, align 4, !tbaa !5
  %5819 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 16
  %5820 = load float, float addrspace(3)* %5819, align 16, !tbaa !5
  %5821 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 16, i32 31), align 4, !tbaa !5
  %5822 = fmul contract float %5820, %5821
  %5823 = fsub contract float %5818, %5822
  store float %5823, float addrspace(3)* %5739, align 4, !tbaa !5
  %5824 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 17
  %5825 = load float, float addrspace(3)* %5824, align 4, !tbaa !5
  %5826 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 17, i32 31), align 4, !tbaa !5
  %5827 = fmul contract float %5825, %5826
  %5828 = fsub contract float %5823, %5827
  store float %5828, float addrspace(3)* %5739, align 4, !tbaa !5
  %5829 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 18
  %5830 = load float, float addrspace(3)* %5829, align 8, !tbaa !5
  %5831 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 18, i32 31), align 4, !tbaa !5
  %5832 = fmul contract float %5830, %5831
  %5833 = fsub contract float %5828, %5832
  store float %5833, float addrspace(3)* %5739, align 4, !tbaa !5
  %5834 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 19
  %5835 = load float, float addrspace(3)* %5834, align 4, !tbaa !5
  %5836 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 19, i32 31), align 4, !tbaa !5
  %5837 = fmul contract float %5835, %5836
  %5838 = fsub contract float %5833, %5837
  store float %5838, float addrspace(3)* %5739, align 4, !tbaa !5
  %5839 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 20
  %5840 = load float, float addrspace(3)* %5839, align 16, !tbaa !5
  %5841 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 20, i32 31), align 4, !tbaa !5
  %5842 = fmul contract float %5840, %5841
  %5843 = fsub contract float %5838, %5842
  store float %5843, float addrspace(3)* %5739, align 4, !tbaa !5
  %5844 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 21
  %5845 = load float, float addrspace(3)* %5844, align 4, !tbaa !5
  %5846 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 21, i32 31), align 4, !tbaa !5
  %5847 = fmul contract float %5845, %5846
  %5848 = fsub contract float %5843, %5847
  store float %5848, float addrspace(3)* %5739, align 4, !tbaa !5
  %5849 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 22
  %5850 = load float, float addrspace(3)* %5849, align 8, !tbaa !5
  %5851 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 22, i32 31), align 4, !tbaa !5
  %5852 = fmul contract float %5850, %5851
  %5853 = fsub contract float %5848, %5852
  store float %5853, float addrspace(3)* %5739, align 4, !tbaa !5
  %5854 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 23
  %5855 = load float, float addrspace(3)* %5854, align 4, !tbaa !5
  %5856 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 23, i32 31), align 4, !tbaa !5
  %5857 = fmul contract float %5855, %5856
  %5858 = fsub contract float %5853, %5857
  store float %5858, float addrspace(3)* %5739, align 4, !tbaa !5
  %5859 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 24
  %5860 = load float, float addrspace(3)* %5859, align 16, !tbaa !5
  %5861 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 24, i32 31), align 4, !tbaa !5
  %5862 = fmul contract float %5860, %5861
  %5863 = fsub contract float %5858, %5862
  store float %5863, float addrspace(3)* %5739, align 4, !tbaa !5
  %5864 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 25
  %5865 = load float, float addrspace(3)* %5864, align 4, !tbaa !5
  %5866 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 25, i32 31), align 4, !tbaa !5
  %5867 = fmul contract float %5865, %5866
  %5868 = fsub contract float %5863, %5867
  store float %5868, float addrspace(3)* %5739, align 4, !tbaa !5
  %5869 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 26
  %5870 = load float, float addrspace(3)* %5869, align 8, !tbaa !5
  %5871 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 26, i32 31), align 4, !tbaa !5
  %5872 = fmul contract float %5870, %5871
  %5873 = fsub contract float %5868, %5872
  store float %5873, float addrspace(3)* %5739, align 4, !tbaa !5
  %5874 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 27
  %5875 = load float, float addrspace(3)* %5874, align 4, !tbaa !5
  %5876 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 27, i32 31), align 4, !tbaa !5
  %5877 = fmul contract float %5875, %5876
  %5878 = fsub contract float %5873, %5877
  store float %5878, float addrspace(3)* %5739, align 4, !tbaa !5
  %5879 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 28
  %5880 = load float, float addrspace(3)* %5879, align 16, !tbaa !5
  %5881 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 28, i32 31), align 4, !tbaa !5
  %5882 = fmul contract float %5880, %5881
  %5883 = fsub contract float %5878, %5882
  store float %5883, float addrspace(3)* %5739, align 4, !tbaa !5
  %5884 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 29
  %5885 = load float, float addrspace(3)* %5884, align 4, !tbaa !5
  %5886 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 29, i32 31), align 4, !tbaa !5
  %5887 = fmul contract float %5885, %5886
  %5888 = fsub contract float %5883, %5887
  store float %5888, float addrspace(3)* %5739, align 4, !tbaa !5
  %5889 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 30
  %5890 = load float, float addrspace(3)* %5889, align 8, !tbaa !5
  %5891 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 30, i32 31), align 4, !tbaa !5
  %5892 = fmul contract float %5890, %5891
  %5893 = fsub contract float %5888, %5892
  store float %5893, float addrspace(3)* %5739, align 4, !tbaa !5
  %5894 = load float, float addrspace(3)* getelementptr inbounds ([32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE3dia, i32 0, i32 31, i32 31), align 4, !tbaa !5
  %5895 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 %3318, i32 31
  %5896 = fdiv contract float %5893, %5894
  store float %5896, float addrspace(3)* %5895, align 4, !tbaa !5
  br label %5897

5897:                                             ; preds = %774, %3317
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  br i1 %6, label %5898, label %6150

5898:                                             ; preds = %5897
  %5899 = add nsw i32 %2, 1
  %5900 = mul nsw i32 %5899, %1
  %5901 = add nsw i32 %5900, %2
  %5902 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %5903 = zext i32 %5902 to i64
  %5904 = shl nuw nsw i64 %5903, 5
  %5905 = add nuw nsw i64 %5, 32
  %5906 = add nuw nsw i64 %5905, %5904
  %5907 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 1, i32 %4
  %5908 = bitcast float addrspace(3)* %5907 to i32 addrspace(3)*
  %5909 = load i32, i32 addrspace(3)* %5908, align 4, !tbaa !5
  %5910 = sext i32 %5901 to i64
  %5911 = add nsw i64 %5906, %5910
  %5912 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5911
  %5913 = bitcast float addrspace(1)* %5912 to i32 addrspace(1)*
  store i32 %5909, i32 addrspace(1)* %5913, align 4, !tbaa !5
  %5914 = add nsw i32 %5901, %1
  %5915 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 2, i32 %4
  %5916 = bitcast float addrspace(3)* %5915 to i32 addrspace(3)*
  %5917 = load i32, i32 addrspace(3)* %5916, align 4, !tbaa !5
  %5918 = sext i32 %5914 to i64
  %5919 = add nsw i64 %5906, %5918
  %5920 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5919
  %5921 = bitcast float addrspace(1)* %5920 to i32 addrspace(1)*
  store i32 %5917, i32 addrspace(1)* %5921, align 4, !tbaa !5
  %5922 = add nsw i32 %5914, %1
  %5923 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 3, i32 %4
  %5924 = bitcast float addrspace(3)* %5923 to i32 addrspace(3)*
  %5925 = load i32, i32 addrspace(3)* %5924, align 4, !tbaa !5
  %5926 = sext i32 %5922 to i64
  %5927 = add nsw i64 %5906, %5926
  %5928 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5927
  %5929 = bitcast float addrspace(1)* %5928 to i32 addrspace(1)*
  store i32 %5925, i32 addrspace(1)* %5929, align 4, !tbaa !5
  %5930 = add nsw i32 %5922, %1
  %5931 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 4, i32 %4
  %5932 = bitcast float addrspace(3)* %5931 to i32 addrspace(3)*
  %5933 = load i32, i32 addrspace(3)* %5932, align 4, !tbaa !5
  %5934 = sext i32 %5930 to i64
  %5935 = add nsw i64 %5906, %5934
  %5936 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5935
  %5937 = bitcast float addrspace(1)* %5936 to i32 addrspace(1)*
  store i32 %5933, i32 addrspace(1)* %5937, align 4, !tbaa !5
  %5938 = add nsw i32 %5930, %1
  %5939 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 5, i32 %4
  %5940 = bitcast float addrspace(3)* %5939 to i32 addrspace(3)*
  %5941 = load i32, i32 addrspace(3)* %5940, align 4, !tbaa !5
  %5942 = sext i32 %5938 to i64
  %5943 = add nsw i64 %5906, %5942
  %5944 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5943
  %5945 = bitcast float addrspace(1)* %5944 to i32 addrspace(1)*
  store i32 %5941, i32 addrspace(1)* %5945, align 4, !tbaa !5
  %5946 = add nsw i32 %5938, %1
  %5947 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 6, i32 %4
  %5948 = bitcast float addrspace(3)* %5947 to i32 addrspace(3)*
  %5949 = load i32, i32 addrspace(3)* %5948, align 4, !tbaa !5
  %5950 = sext i32 %5946 to i64
  %5951 = add nsw i64 %5906, %5950
  %5952 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5951
  %5953 = bitcast float addrspace(1)* %5952 to i32 addrspace(1)*
  store i32 %5949, i32 addrspace(1)* %5953, align 4, !tbaa !5
  %5954 = add nsw i32 %5946, %1
  %5955 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 7, i32 %4
  %5956 = bitcast float addrspace(3)* %5955 to i32 addrspace(3)*
  %5957 = load i32, i32 addrspace(3)* %5956, align 4, !tbaa !5
  %5958 = sext i32 %5954 to i64
  %5959 = add nsw i64 %5906, %5958
  %5960 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5959
  %5961 = bitcast float addrspace(1)* %5960 to i32 addrspace(1)*
  store i32 %5957, i32 addrspace(1)* %5961, align 4, !tbaa !5
  %5962 = add nsw i32 %5954, %1
  %5963 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 8, i32 %4
  %5964 = bitcast float addrspace(3)* %5963 to i32 addrspace(3)*
  %5965 = load i32, i32 addrspace(3)* %5964, align 4, !tbaa !5
  %5966 = sext i32 %5962 to i64
  %5967 = add nsw i64 %5906, %5966
  %5968 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5967
  %5969 = bitcast float addrspace(1)* %5968 to i32 addrspace(1)*
  store i32 %5965, i32 addrspace(1)* %5969, align 4, !tbaa !5
  %5970 = add nsw i32 %5962, %1
  %5971 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 9, i32 %4
  %5972 = bitcast float addrspace(3)* %5971 to i32 addrspace(3)*
  %5973 = load i32, i32 addrspace(3)* %5972, align 4, !tbaa !5
  %5974 = sext i32 %5970 to i64
  %5975 = add nsw i64 %5906, %5974
  %5976 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5975
  %5977 = bitcast float addrspace(1)* %5976 to i32 addrspace(1)*
  store i32 %5973, i32 addrspace(1)* %5977, align 4, !tbaa !5
  %5978 = add nsw i32 %5970, %1
  %5979 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 10, i32 %4
  %5980 = bitcast float addrspace(3)* %5979 to i32 addrspace(3)*
  %5981 = load i32, i32 addrspace(3)* %5980, align 4, !tbaa !5
  %5982 = sext i32 %5978 to i64
  %5983 = add nsw i64 %5906, %5982
  %5984 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5983
  %5985 = bitcast float addrspace(1)* %5984 to i32 addrspace(1)*
  store i32 %5981, i32 addrspace(1)* %5985, align 4, !tbaa !5
  %5986 = add nsw i32 %5978, %1
  %5987 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 11, i32 %4
  %5988 = bitcast float addrspace(3)* %5987 to i32 addrspace(3)*
  %5989 = load i32, i32 addrspace(3)* %5988, align 4, !tbaa !5
  %5990 = sext i32 %5986 to i64
  %5991 = add nsw i64 %5906, %5990
  %5992 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5991
  %5993 = bitcast float addrspace(1)* %5992 to i32 addrspace(1)*
  store i32 %5989, i32 addrspace(1)* %5993, align 4, !tbaa !5
  %5994 = add nsw i32 %5986, %1
  %5995 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 12, i32 %4
  %5996 = bitcast float addrspace(3)* %5995 to i32 addrspace(3)*
  %5997 = load i32, i32 addrspace(3)* %5996, align 4, !tbaa !5
  %5998 = sext i32 %5994 to i64
  %5999 = add nsw i64 %5906, %5998
  %6000 = getelementptr inbounds float, float addrspace(1)* %0, i64 %5999
  %6001 = bitcast float addrspace(1)* %6000 to i32 addrspace(1)*
  store i32 %5997, i32 addrspace(1)* %6001, align 4, !tbaa !5
  %6002 = add nsw i32 %5994, %1
  %6003 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 13, i32 %4
  %6004 = bitcast float addrspace(3)* %6003 to i32 addrspace(3)*
  %6005 = load i32, i32 addrspace(3)* %6004, align 4, !tbaa !5
  %6006 = sext i32 %6002 to i64
  %6007 = add nsw i64 %5906, %6006
  %6008 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6007
  %6009 = bitcast float addrspace(1)* %6008 to i32 addrspace(1)*
  store i32 %6005, i32 addrspace(1)* %6009, align 4, !tbaa !5
  %6010 = add nsw i32 %6002, %1
  %6011 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 14, i32 %4
  %6012 = bitcast float addrspace(3)* %6011 to i32 addrspace(3)*
  %6013 = load i32, i32 addrspace(3)* %6012, align 4, !tbaa !5
  %6014 = sext i32 %6010 to i64
  %6015 = add nsw i64 %5906, %6014
  %6016 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6015
  %6017 = bitcast float addrspace(1)* %6016 to i32 addrspace(1)*
  store i32 %6013, i32 addrspace(1)* %6017, align 4, !tbaa !5
  %6018 = add nsw i32 %6010, %1
  %6019 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 15, i32 %4
  %6020 = bitcast float addrspace(3)* %6019 to i32 addrspace(3)*
  %6021 = load i32, i32 addrspace(3)* %6020, align 4, !tbaa !5
  %6022 = sext i32 %6018 to i64
  %6023 = add nsw i64 %5906, %6022
  %6024 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6023
  %6025 = bitcast float addrspace(1)* %6024 to i32 addrspace(1)*
  store i32 %6021, i32 addrspace(1)* %6025, align 4, !tbaa !5
  %6026 = add nsw i32 %6018, %1
  %6027 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 16, i32 %4
  %6028 = bitcast float addrspace(3)* %6027 to i32 addrspace(3)*
  %6029 = load i32, i32 addrspace(3)* %6028, align 4, !tbaa !5
  %6030 = sext i32 %6026 to i64
  %6031 = add nsw i64 %5906, %6030
  %6032 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6031
  %6033 = bitcast float addrspace(1)* %6032 to i32 addrspace(1)*
  store i32 %6029, i32 addrspace(1)* %6033, align 4, !tbaa !5
  %6034 = add nsw i32 %6026, %1
  %6035 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 17, i32 %4
  %6036 = bitcast float addrspace(3)* %6035 to i32 addrspace(3)*
  %6037 = load i32, i32 addrspace(3)* %6036, align 4, !tbaa !5
  %6038 = sext i32 %6034 to i64
  %6039 = add nsw i64 %5906, %6038
  %6040 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6039
  %6041 = bitcast float addrspace(1)* %6040 to i32 addrspace(1)*
  store i32 %6037, i32 addrspace(1)* %6041, align 4, !tbaa !5
  %6042 = add nsw i32 %6034, %1
  %6043 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 18, i32 %4
  %6044 = bitcast float addrspace(3)* %6043 to i32 addrspace(3)*
  %6045 = load i32, i32 addrspace(3)* %6044, align 4, !tbaa !5
  %6046 = sext i32 %6042 to i64
  %6047 = add nsw i64 %5906, %6046
  %6048 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6047
  %6049 = bitcast float addrspace(1)* %6048 to i32 addrspace(1)*
  store i32 %6045, i32 addrspace(1)* %6049, align 4, !tbaa !5
  %6050 = add nsw i32 %6042, %1
  %6051 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 19, i32 %4
  %6052 = bitcast float addrspace(3)* %6051 to i32 addrspace(3)*
  %6053 = load i32, i32 addrspace(3)* %6052, align 4, !tbaa !5
  %6054 = sext i32 %6050 to i64
  %6055 = add nsw i64 %5906, %6054
  %6056 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6055
  %6057 = bitcast float addrspace(1)* %6056 to i32 addrspace(1)*
  store i32 %6053, i32 addrspace(1)* %6057, align 4, !tbaa !5
  %6058 = add nsw i32 %6050, %1
  %6059 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 20, i32 %4
  %6060 = bitcast float addrspace(3)* %6059 to i32 addrspace(3)*
  %6061 = load i32, i32 addrspace(3)* %6060, align 4, !tbaa !5
  %6062 = sext i32 %6058 to i64
  %6063 = add nsw i64 %5906, %6062
  %6064 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6063
  %6065 = bitcast float addrspace(1)* %6064 to i32 addrspace(1)*
  store i32 %6061, i32 addrspace(1)* %6065, align 4, !tbaa !5
  %6066 = add nsw i32 %6058, %1
  %6067 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 21, i32 %4
  %6068 = bitcast float addrspace(3)* %6067 to i32 addrspace(3)*
  %6069 = load i32, i32 addrspace(3)* %6068, align 4, !tbaa !5
  %6070 = sext i32 %6066 to i64
  %6071 = add nsw i64 %5906, %6070
  %6072 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6071
  %6073 = bitcast float addrspace(1)* %6072 to i32 addrspace(1)*
  store i32 %6069, i32 addrspace(1)* %6073, align 4, !tbaa !5
  %6074 = add nsw i32 %6066, %1
  %6075 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 22, i32 %4
  %6076 = bitcast float addrspace(3)* %6075 to i32 addrspace(3)*
  %6077 = load i32, i32 addrspace(3)* %6076, align 4, !tbaa !5
  %6078 = sext i32 %6074 to i64
  %6079 = add nsw i64 %5906, %6078
  %6080 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6079
  %6081 = bitcast float addrspace(1)* %6080 to i32 addrspace(1)*
  store i32 %6077, i32 addrspace(1)* %6081, align 4, !tbaa !5
  %6082 = add nsw i32 %6074, %1
  %6083 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 23, i32 %4
  %6084 = bitcast float addrspace(3)* %6083 to i32 addrspace(3)*
  %6085 = load i32, i32 addrspace(3)* %6084, align 4, !tbaa !5
  %6086 = sext i32 %6082 to i64
  %6087 = add nsw i64 %5906, %6086
  %6088 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6087
  %6089 = bitcast float addrspace(1)* %6088 to i32 addrspace(1)*
  store i32 %6085, i32 addrspace(1)* %6089, align 4, !tbaa !5
  %6090 = add nsw i32 %6082, %1
  %6091 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 24, i32 %4
  %6092 = bitcast float addrspace(3)* %6091 to i32 addrspace(3)*
  %6093 = load i32, i32 addrspace(3)* %6092, align 4, !tbaa !5
  %6094 = sext i32 %6090 to i64
  %6095 = add nsw i64 %5906, %6094
  %6096 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6095
  %6097 = bitcast float addrspace(1)* %6096 to i32 addrspace(1)*
  store i32 %6093, i32 addrspace(1)* %6097, align 4, !tbaa !5
  %6098 = add nsw i32 %6090, %1
  %6099 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 25, i32 %4
  %6100 = bitcast float addrspace(3)* %6099 to i32 addrspace(3)*
  %6101 = load i32, i32 addrspace(3)* %6100, align 4, !tbaa !5
  %6102 = sext i32 %6098 to i64
  %6103 = add nsw i64 %5906, %6102
  %6104 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6103
  %6105 = bitcast float addrspace(1)* %6104 to i32 addrspace(1)*
  store i32 %6101, i32 addrspace(1)* %6105, align 4, !tbaa !5
  %6106 = add nsw i32 %6098, %1
  %6107 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 26, i32 %4
  %6108 = bitcast float addrspace(3)* %6107 to i32 addrspace(3)*
  %6109 = load i32, i32 addrspace(3)* %6108, align 4, !tbaa !5
  %6110 = sext i32 %6106 to i64
  %6111 = add nsw i64 %5906, %6110
  %6112 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6111
  %6113 = bitcast float addrspace(1)* %6112 to i32 addrspace(1)*
  store i32 %6109, i32 addrspace(1)* %6113, align 4, !tbaa !5
  %6114 = add nsw i32 %6106, %1
  %6115 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 27, i32 %4
  %6116 = bitcast float addrspace(3)* %6115 to i32 addrspace(3)*
  %6117 = load i32, i32 addrspace(3)* %6116, align 4, !tbaa !5
  %6118 = sext i32 %6114 to i64
  %6119 = add nsw i64 %5906, %6118
  %6120 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6119
  %6121 = bitcast float addrspace(1)* %6120 to i32 addrspace(1)*
  store i32 %6117, i32 addrspace(1)* %6121, align 4, !tbaa !5
  %6122 = add nsw i32 %6114, %1
  %6123 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 28, i32 %4
  %6124 = bitcast float addrspace(3)* %6123 to i32 addrspace(3)*
  %6125 = load i32, i32 addrspace(3)* %6124, align 4, !tbaa !5
  %6126 = sext i32 %6122 to i64
  %6127 = add nsw i64 %5906, %6126
  %6128 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6127
  %6129 = bitcast float addrspace(1)* %6128 to i32 addrspace(1)*
  store i32 %6125, i32 addrspace(1)* %6129, align 4, !tbaa !5
  %6130 = add nsw i32 %6122, %1
  %6131 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 29, i32 %4
  %6132 = bitcast float addrspace(3)* %6131 to i32 addrspace(3)*
  %6133 = load i32, i32 addrspace(3)* %6132, align 4, !tbaa !5
  %6134 = sext i32 %6130 to i64
  %6135 = add nsw i64 %5906, %6134
  %6136 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6135
  %6137 = bitcast float addrspace(1)* %6136 to i32 addrspace(1)*
  store i32 %6133, i32 addrspace(1)* %6137, align 4, !tbaa !5
  %6138 = add nsw i32 %6130, %1
  %6139 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 30, i32 %4
  %6140 = bitcast float addrspace(3)* %6139 to i32 addrspace(3)*
  %6141 = load i32, i32 addrspace(3)* %6140, align 4, !tbaa !5
  %6142 = sext i32 %6138 to i64
  %6143 = add nsw i64 %5906, %6142
  %6144 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6143
  %6145 = bitcast float addrspace(1)* %6144 to i32 addrspace(1)*
  store i32 %6141, i32 addrspace(1)* %6145, align 4, !tbaa !5
  %6146 = add nsw i32 %6138, %1
  %6147 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_row, i32 0, i32 31, i32 %4
  %6148 = sext i32 %6146 to i64
  %6149 = add nsw i64 %5906, %6148
  br label %6409

6150:                                             ; preds = %5897
  %6151 = add nsw i32 %4, -32
  %6152 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %6153 = shl i32 %6152, 5
  %6154 = add i32 %2, 32
  %6155 = add i32 %6154, %6153
  %6156 = mul i32 %6155, %1
  %6157 = add i32 %6156, %2
  %6158 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 0, i32 %6151
  %6159 = bitcast float addrspace(3)* %6158 to i32 addrspace(3)*
  %6160 = load i32, i32 addrspace(3)* %6159, align 4, !tbaa !5
  %6161 = add nsw i32 %6157, %6151
  %6162 = sext i32 %6161 to i64
  %6163 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6162
  %6164 = bitcast float addrspace(1)* %6163 to i32 addrspace(1)*
  store i32 %6160, i32 addrspace(1)* %6164, align 4, !tbaa !5
  %6165 = add nsw i32 %6157, %1
  %6166 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 1, i32 %6151
  %6167 = bitcast float addrspace(3)* %6166 to i32 addrspace(3)*
  %6168 = load i32, i32 addrspace(3)* %6167, align 4, !tbaa !5
  %6169 = add nsw i32 %6165, %6151
  %6170 = sext i32 %6169 to i64
  %6171 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6170
  %6172 = bitcast float addrspace(1)* %6171 to i32 addrspace(1)*
  store i32 %6168, i32 addrspace(1)* %6172, align 4, !tbaa !5
  %6173 = add nsw i32 %6165, %1
  %6174 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 2, i32 %6151
  %6175 = bitcast float addrspace(3)* %6174 to i32 addrspace(3)*
  %6176 = load i32, i32 addrspace(3)* %6175, align 4, !tbaa !5
  %6177 = add nsw i32 %6173, %6151
  %6178 = sext i32 %6177 to i64
  %6179 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6178
  %6180 = bitcast float addrspace(1)* %6179 to i32 addrspace(1)*
  store i32 %6176, i32 addrspace(1)* %6180, align 4, !tbaa !5
  %6181 = add nsw i32 %6173, %1
  %6182 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 3, i32 %6151
  %6183 = bitcast float addrspace(3)* %6182 to i32 addrspace(3)*
  %6184 = load i32, i32 addrspace(3)* %6183, align 4, !tbaa !5
  %6185 = add nsw i32 %6181, %6151
  %6186 = sext i32 %6185 to i64
  %6187 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6186
  %6188 = bitcast float addrspace(1)* %6187 to i32 addrspace(1)*
  store i32 %6184, i32 addrspace(1)* %6188, align 4, !tbaa !5
  %6189 = add nsw i32 %6181, %1
  %6190 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 4, i32 %6151
  %6191 = bitcast float addrspace(3)* %6190 to i32 addrspace(3)*
  %6192 = load i32, i32 addrspace(3)* %6191, align 4, !tbaa !5
  %6193 = add nsw i32 %6189, %6151
  %6194 = sext i32 %6193 to i64
  %6195 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6194
  %6196 = bitcast float addrspace(1)* %6195 to i32 addrspace(1)*
  store i32 %6192, i32 addrspace(1)* %6196, align 4, !tbaa !5
  %6197 = add nsw i32 %6189, %1
  %6198 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 5, i32 %6151
  %6199 = bitcast float addrspace(3)* %6198 to i32 addrspace(3)*
  %6200 = load i32, i32 addrspace(3)* %6199, align 4, !tbaa !5
  %6201 = add nsw i32 %6197, %6151
  %6202 = sext i32 %6201 to i64
  %6203 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6202
  %6204 = bitcast float addrspace(1)* %6203 to i32 addrspace(1)*
  store i32 %6200, i32 addrspace(1)* %6204, align 4, !tbaa !5
  %6205 = add nsw i32 %6197, %1
  %6206 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 6, i32 %6151
  %6207 = bitcast float addrspace(3)* %6206 to i32 addrspace(3)*
  %6208 = load i32, i32 addrspace(3)* %6207, align 4, !tbaa !5
  %6209 = add nsw i32 %6205, %6151
  %6210 = sext i32 %6209 to i64
  %6211 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6210
  %6212 = bitcast float addrspace(1)* %6211 to i32 addrspace(1)*
  store i32 %6208, i32 addrspace(1)* %6212, align 4, !tbaa !5
  %6213 = add nsw i32 %6205, %1
  %6214 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 7, i32 %6151
  %6215 = bitcast float addrspace(3)* %6214 to i32 addrspace(3)*
  %6216 = load i32, i32 addrspace(3)* %6215, align 4, !tbaa !5
  %6217 = add nsw i32 %6213, %6151
  %6218 = sext i32 %6217 to i64
  %6219 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6218
  %6220 = bitcast float addrspace(1)* %6219 to i32 addrspace(1)*
  store i32 %6216, i32 addrspace(1)* %6220, align 4, !tbaa !5
  %6221 = add nsw i32 %6213, %1
  %6222 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 8, i32 %6151
  %6223 = bitcast float addrspace(3)* %6222 to i32 addrspace(3)*
  %6224 = load i32, i32 addrspace(3)* %6223, align 4, !tbaa !5
  %6225 = add nsw i32 %6221, %6151
  %6226 = sext i32 %6225 to i64
  %6227 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6226
  %6228 = bitcast float addrspace(1)* %6227 to i32 addrspace(1)*
  store i32 %6224, i32 addrspace(1)* %6228, align 4, !tbaa !5
  %6229 = add nsw i32 %6221, %1
  %6230 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 9, i32 %6151
  %6231 = bitcast float addrspace(3)* %6230 to i32 addrspace(3)*
  %6232 = load i32, i32 addrspace(3)* %6231, align 4, !tbaa !5
  %6233 = add nsw i32 %6229, %6151
  %6234 = sext i32 %6233 to i64
  %6235 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6234
  %6236 = bitcast float addrspace(1)* %6235 to i32 addrspace(1)*
  store i32 %6232, i32 addrspace(1)* %6236, align 4, !tbaa !5
  %6237 = add nsw i32 %6229, %1
  %6238 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 10, i32 %6151
  %6239 = bitcast float addrspace(3)* %6238 to i32 addrspace(3)*
  %6240 = load i32, i32 addrspace(3)* %6239, align 4, !tbaa !5
  %6241 = add nsw i32 %6237, %6151
  %6242 = sext i32 %6241 to i64
  %6243 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6242
  %6244 = bitcast float addrspace(1)* %6243 to i32 addrspace(1)*
  store i32 %6240, i32 addrspace(1)* %6244, align 4, !tbaa !5
  %6245 = add nsw i32 %6237, %1
  %6246 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 11, i32 %6151
  %6247 = bitcast float addrspace(3)* %6246 to i32 addrspace(3)*
  %6248 = load i32, i32 addrspace(3)* %6247, align 4, !tbaa !5
  %6249 = add nsw i32 %6245, %6151
  %6250 = sext i32 %6249 to i64
  %6251 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6250
  %6252 = bitcast float addrspace(1)* %6251 to i32 addrspace(1)*
  store i32 %6248, i32 addrspace(1)* %6252, align 4, !tbaa !5
  %6253 = add nsw i32 %6245, %1
  %6254 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 12, i32 %6151
  %6255 = bitcast float addrspace(3)* %6254 to i32 addrspace(3)*
  %6256 = load i32, i32 addrspace(3)* %6255, align 4, !tbaa !5
  %6257 = add nsw i32 %6253, %6151
  %6258 = sext i32 %6257 to i64
  %6259 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6258
  %6260 = bitcast float addrspace(1)* %6259 to i32 addrspace(1)*
  store i32 %6256, i32 addrspace(1)* %6260, align 4, !tbaa !5
  %6261 = add nsw i32 %6253, %1
  %6262 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 13, i32 %6151
  %6263 = bitcast float addrspace(3)* %6262 to i32 addrspace(3)*
  %6264 = load i32, i32 addrspace(3)* %6263, align 4, !tbaa !5
  %6265 = add nsw i32 %6261, %6151
  %6266 = sext i32 %6265 to i64
  %6267 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6266
  %6268 = bitcast float addrspace(1)* %6267 to i32 addrspace(1)*
  store i32 %6264, i32 addrspace(1)* %6268, align 4, !tbaa !5
  %6269 = add nsw i32 %6261, %1
  %6270 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 14, i32 %6151
  %6271 = bitcast float addrspace(3)* %6270 to i32 addrspace(3)*
  %6272 = load i32, i32 addrspace(3)* %6271, align 4, !tbaa !5
  %6273 = add nsw i32 %6269, %6151
  %6274 = sext i32 %6273 to i64
  %6275 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6274
  %6276 = bitcast float addrspace(1)* %6275 to i32 addrspace(1)*
  store i32 %6272, i32 addrspace(1)* %6276, align 4, !tbaa !5
  %6277 = add nsw i32 %6269, %1
  %6278 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 15, i32 %6151
  %6279 = bitcast float addrspace(3)* %6278 to i32 addrspace(3)*
  %6280 = load i32, i32 addrspace(3)* %6279, align 4, !tbaa !5
  %6281 = add nsw i32 %6277, %6151
  %6282 = sext i32 %6281 to i64
  %6283 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6282
  %6284 = bitcast float addrspace(1)* %6283 to i32 addrspace(1)*
  store i32 %6280, i32 addrspace(1)* %6284, align 4, !tbaa !5
  %6285 = add nsw i32 %6277, %1
  %6286 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 16, i32 %6151
  %6287 = bitcast float addrspace(3)* %6286 to i32 addrspace(3)*
  %6288 = load i32, i32 addrspace(3)* %6287, align 4, !tbaa !5
  %6289 = add nsw i32 %6285, %6151
  %6290 = sext i32 %6289 to i64
  %6291 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6290
  %6292 = bitcast float addrspace(1)* %6291 to i32 addrspace(1)*
  store i32 %6288, i32 addrspace(1)* %6292, align 4, !tbaa !5
  %6293 = add nsw i32 %6285, %1
  %6294 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 17, i32 %6151
  %6295 = bitcast float addrspace(3)* %6294 to i32 addrspace(3)*
  %6296 = load i32, i32 addrspace(3)* %6295, align 4, !tbaa !5
  %6297 = add nsw i32 %6293, %6151
  %6298 = sext i32 %6297 to i64
  %6299 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6298
  %6300 = bitcast float addrspace(1)* %6299 to i32 addrspace(1)*
  store i32 %6296, i32 addrspace(1)* %6300, align 4, !tbaa !5
  %6301 = add nsw i32 %6293, %1
  %6302 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 18, i32 %6151
  %6303 = bitcast float addrspace(3)* %6302 to i32 addrspace(3)*
  %6304 = load i32, i32 addrspace(3)* %6303, align 4, !tbaa !5
  %6305 = add nsw i32 %6301, %6151
  %6306 = sext i32 %6305 to i64
  %6307 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6306
  %6308 = bitcast float addrspace(1)* %6307 to i32 addrspace(1)*
  store i32 %6304, i32 addrspace(1)* %6308, align 4, !tbaa !5
  %6309 = add nsw i32 %6301, %1
  %6310 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 19, i32 %6151
  %6311 = bitcast float addrspace(3)* %6310 to i32 addrspace(3)*
  %6312 = load i32, i32 addrspace(3)* %6311, align 4, !tbaa !5
  %6313 = add nsw i32 %6309, %6151
  %6314 = sext i32 %6313 to i64
  %6315 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6314
  %6316 = bitcast float addrspace(1)* %6315 to i32 addrspace(1)*
  store i32 %6312, i32 addrspace(1)* %6316, align 4, !tbaa !5
  %6317 = add nsw i32 %6309, %1
  %6318 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 20, i32 %6151
  %6319 = bitcast float addrspace(3)* %6318 to i32 addrspace(3)*
  %6320 = load i32, i32 addrspace(3)* %6319, align 4, !tbaa !5
  %6321 = add nsw i32 %6317, %6151
  %6322 = sext i32 %6321 to i64
  %6323 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6322
  %6324 = bitcast float addrspace(1)* %6323 to i32 addrspace(1)*
  store i32 %6320, i32 addrspace(1)* %6324, align 4, !tbaa !5
  %6325 = add nsw i32 %6317, %1
  %6326 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 21, i32 %6151
  %6327 = bitcast float addrspace(3)* %6326 to i32 addrspace(3)*
  %6328 = load i32, i32 addrspace(3)* %6327, align 4, !tbaa !5
  %6329 = add nsw i32 %6325, %6151
  %6330 = sext i32 %6329 to i64
  %6331 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6330
  %6332 = bitcast float addrspace(1)* %6331 to i32 addrspace(1)*
  store i32 %6328, i32 addrspace(1)* %6332, align 4, !tbaa !5
  %6333 = add nsw i32 %6325, %1
  %6334 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 22, i32 %6151
  %6335 = bitcast float addrspace(3)* %6334 to i32 addrspace(3)*
  %6336 = load i32, i32 addrspace(3)* %6335, align 4, !tbaa !5
  %6337 = add nsw i32 %6333, %6151
  %6338 = sext i32 %6337 to i64
  %6339 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6338
  %6340 = bitcast float addrspace(1)* %6339 to i32 addrspace(1)*
  store i32 %6336, i32 addrspace(1)* %6340, align 4, !tbaa !5
  %6341 = add nsw i32 %6333, %1
  %6342 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 23, i32 %6151
  %6343 = bitcast float addrspace(3)* %6342 to i32 addrspace(3)*
  %6344 = load i32, i32 addrspace(3)* %6343, align 4, !tbaa !5
  %6345 = add nsw i32 %6341, %6151
  %6346 = sext i32 %6345 to i64
  %6347 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6346
  %6348 = bitcast float addrspace(1)* %6347 to i32 addrspace(1)*
  store i32 %6344, i32 addrspace(1)* %6348, align 4, !tbaa !5
  %6349 = add nsw i32 %6341, %1
  %6350 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 24, i32 %6151
  %6351 = bitcast float addrspace(3)* %6350 to i32 addrspace(3)*
  %6352 = load i32, i32 addrspace(3)* %6351, align 4, !tbaa !5
  %6353 = add nsw i32 %6349, %6151
  %6354 = sext i32 %6353 to i64
  %6355 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6354
  %6356 = bitcast float addrspace(1)* %6355 to i32 addrspace(1)*
  store i32 %6352, i32 addrspace(1)* %6356, align 4, !tbaa !5
  %6357 = add nsw i32 %6349, %1
  %6358 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 25, i32 %6151
  %6359 = bitcast float addrspace(3)* %6358 to i32 addrspace(3)*
  %6360 = load i32, i32 addrspace(3)* %6359, align 4, !tbaa !5
  %6361 = add nsw i32 %6357, %6151
  %6362 = sext i32 %6361 to i64
  %6363 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6362
  %6364 = bitcast float addrspace(1)* %6363 to i32 addrspace(1)*
  store i32 %6360, i32 addrspace(1)* %6364, align 4, !tbaa !5
  %6365 = add nsw i32 %6357, %1
  %6366 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 26, i32 %6151
  %6367 = bitcast float addrspace(3)* %6366 to i32 addrspace(3)*
  %6368 = load i32, i32 addrspace(3)* %6367, align 4, !tbaa !5
  %6369 = add nsw i32 %6365, %6151
  %6370 = sext i32 %6369 to i64
  %6371 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6370
  %6372 = bitcast float addrspace(1)* %6371 to i32 addrspace(1)*
  store i32 %6368, i32 addrspace(1)* %6372, align 4, !tbaa !5
  %6373 = add nsw i32 %6365, %1
  %6374 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 27, i32 %6151
  %6375 = bitcast float addrspace(3)* %6374 to i32 addrspace(3)*
  %6376 = load i32, i32 addrspace(3)* %6375, align 4, !tbaa !5
  %6377 = add nsw i32 %6373, %6151
  %6378 = sext i32 %6377 to i64
  %6379 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6378
  %6380 = bitcast float addrspace(1)* %6379 to i32 addrspace(1)*
  store i32 %6376, i32 addrspace(1)* %6380, align 4, !tbaa !5
  %6381 = add nsw i32 %6373, %1
  %6382 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 28, i32 %6151
  %6383 = bitcast float addrspace(3)* %6382 to i32 addrspace(3)*
  %6384 = load i32, i32 addrspace(3)* %6383, align 4, !tbaa !5
  %6385 = add nsw i32 %6381, %6151
  %6386 = sext i32 %6385 to i64
  %6387 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6386
  %6388 = bitcast float addrspace(1)* %6387 to i32 addrspace(1)*
  store i32 %6384, i32 addrspace(1)* %6388, align 4, !tbaa !5
  %6389 = add nsw i32 %6381, %1
  %6390 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 29, i32 %6151
  %6391 = bitcast float addrspace(3)* %6390 to i32 addrspace(3)*
  %6392 = load i32, i32 addrspace(3)* %6391, align 4, !tbaa !5
  %6393 = add nsw i32 %6389, %6151
  %6394 = sext i32 %6393 to i64
  %6395 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6394
  %6396 = bitcast float addrspace(1)* %6395 to i32 addrspace(1)*
  store i32 %6392, i32 addrspace(1)* %6396, align 4, !tbaa !5
  %6397 = add nsw i32 %6389, %1
  %6398 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 30, i32 %6151
  %6399 = bitcast float addrspace(3)* %6398 to i32 addrspace(3)*
  %6400 = load i32, i32 addrspace(3)* %6399, align 4, !tbaa !5
  %6401 = add nsw i32 %6397, %6151
  %6402 = sext i32 %6401 to i64
  %6403 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6402
  %6404 = bitcast float addrspace(1)* %6403 to i32 addrspace(1)*
  store i32 %6400, i32 addrspace(1)* %6404, align 4, !tbaa !5
  %6405 = add nsw i32 %6397, %1
  %6406 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ13lud_perimeterPfiiE8peri_col, i32 0, i32 31, i32 %6151
  %6407 = add nsw i32 %6405, %6151
  %6408 = sext i32 %6407 to i64
  br label %6409

6409:                                             ; preds = %6150, %5898
  %6410 = phi i64 [ %6408, %6150 ], [ %6149, %5898 ]
  %6411 = phi float addrspace(3)* [ %6406, %6150 ], [ %6147, %5898 ]
  %6412 = bitcast float addrspace(3)* %6411 to i32 addrspace(3)*
  %6413 = load i32, i32 addrspace(3)* %6412, align 4, !tbaa !5
  %6414 = getelementptr inbounds float, float addrspace(1)* %0, i64 %6410
  %6415 = bitcast float addrspace(1)* %6414 to i32 addrspace(1)*
  store i32 %6413, i32 addrspace(1)* %6415, align 4, !tbaa !5
  ret void
}

; Function Attrs: convergent norecurse nounwind
define protected amdgpu_kernel void @_Z12lud_internalPfii(float addrspace(1)* nocapture %0, i32 %1, i32 %2) local_unnamed_addr #0 {
  %4 = sext i32 %2 to i64
  %5 = tail call i32 @llvm.amdgcn.workgroup.id.y() #3
  %6 = shl i32 %5, 5
  %7 = add i32 %2, 32
  %8 = add i32 %7, %6
  %9 = tail call i32 @llvm.amdgcn.workgroup.id.x() #3
  %10 = shl i32 %9, 5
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
  %25 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 %12, i32 %18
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
  %35 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 %18
  %36 = bitcast float addrspace(3)* %35 to i32 addrspace(3)*
  store i32 %34, i32 addrspace(3)* %36, align 4, !tbaa !5
  fence syncscope("workgroup") release
  tail call void @llvm.amdgcn.s.barrier() #3
  fence syncscope("workgroup") acquire
  %37 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 0
  %38 = load float, float addrspace(3)* %37, align 16, !tbaa !5
  %39 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 0, i32 %18
  %40 = load float, float addrspace(3)* %39, align 4, !tbaa !5
  %41 = fmul contract float %38, %40
  %42 = fadd contract float %41, 0.000000e+00
  %43 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 1
  %44 = load float, float addrspace(3)* %43, align 4, !tbaa !5
  %45 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 1, i32 %18
  %46 = load float, float addrspace(3)* %45, align 4, !tbaa !5
  %47 = fmul contract float %44, %46
  %48 = fadd contract float %42, %47
  %49 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 2
  %50 = load float, float addrspace(3)* %49, align 8, !tbaa !5
  %51 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 2, i32 %18
  %52 = load float, float addrspace(3)* %51, align 4, !tbaa !5
  %53 = fmul contract float %50, %52
  %54 = fadd contract float %48, %53
  %55 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 3
  %56 = load float, float addrspace(3)* %55, align 4, !tbaa !5
  %57 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 3, i32 %18
  %58 = load float, float addrspace(3)* %57, align 4, !tbaa !5
  %59 = fmul contract float %56, %58
  %60 = fadd contract float %54, %59
  %61 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 4
  %62 = load float, float addrspace(3)* %61, align 16, !tbaa !5
  %63 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 4, i32 %18
  %64 = load float, float addrspace(3)* %63, align 4, !tbaa !5
  %65 = fmul contract float %62, %64
  %66 = fadd contract float %60, %65
  %67 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 5
  %68 = load float, float addrspace(3)* %67, align 4, !tbaa !5
  %69 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 5, i32 %18
  %70 = load float, float addrspace(3)* %69, align 4, !tbaa !5
  %71 = fmul contract float %68, %70
  %72 = fadd contract float %66, %71
  %73 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 6
  %74 = load float, float addrspace(3)* %73, align 8, !tbaa !5
  %75 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 6, i32 %18
  %76 = load float, float addrspace(3)* %75, align 4, !tbaa !5
  %77 = fmul contract float %74, %76
  %78 = fadd contract float %72, %77
  %79 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 7
  %80 = load float, float addrspace(3)* %79, align 4, !tbaa !5
  %81 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 7, i32 %18
  %82 = load float, float addrspace(3)* %81, align 4, !tbaa !5
  %83 = fmul contract float %80, %82
  %84 = fadd contract float %78, %83
  %85 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 8
  %86 = load float, float addrspace(3)* %85, align 16, !tbaa !5
  %87 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 8, i32 %18
  %88 = load float, float addrspace(3)* %87, align 4, !tbaa !5
  %89 = fmul contract float %86, %88
  %90 = fadd contract float %84, %89
  %91 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 9
  %92 = load float, float addrspace(3)* %91, align 4, !tbaa !5
  %93 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 9, i32 %18
  %94 = load float, float addrspace(3)* %93, align 4, !tbaa !5
  %95 = fmul contract float %92, %94
  %96 = fadd contract float %90, %95
  %97 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 10
  %98 = load float, float addrspace(3)* %97, align 8, !tbaa !5
  %99 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 10, i32 %18
  %100 = load float, float addrspace(3)* %99, align 4, !tbaa !5
  %101 = fmul contract float %98, %100
  %102 = fadd contract float %96, %101
  %103 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 11
  %104 = load float, float addrspace(3)* %103, align 4, !tbaa !5
  %105 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 11, i32 %18
  %106 = load float, float addrspace(3)* %105, align 4, !tbaa !5
  %107 = fmul contract float %104, %106
  %108 = fadd contract float %102, %107
  %109 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 12
  %110 = load float, float addrspace(3)* %109, align 16, !tbaa !5
  %111 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 12, i32 %18
  %112 = load float, float addrspace(3)* %111, align 4, !tbaa !5
  %113 = fmul contract float %110, %112
  %114 = fadd contract float %108, %113
  %115 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 13
  %116 = load float, float addrspace(3)* %115, align 4, !tbaa !5
  %117 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 13, i32 %18
  %118 = load float, float addrspace(3)* %117, align 4, !tbaa !5
  %119 = fmul contract float %116, %118
  %120 = fadd contract float %114, %119
  %121 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 14
  %122 = load float, float addrspace(3)* %121, align 8, !tbaa !5
  %123 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 14, i32 %18
  %124 = load float, float addrspace(3)* %123, align 4, !tbaa !5
  %125 = fmul contract float %122, %124
  %126 = fadd contract float %120, %125
  %127 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 15
  %128 = load float, float addrspace(3)* %127, align 4, !tbaa !5
  %129 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 15, i32 %18
  %130 = load float, float addrspace(3)* %129, align 4, !tbaa !5
  %131 = fmul contract float %128, %130
  %132 = fadd contract float %126, %131
  %133 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 16
  %134 = load float, float addrspace(3)* %133, align 16, !tbaa !5
  %135 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 16, i32 %18
  %136 = load float, float addrspace(3)* %135, align 4, !tbaa !5
  %137 = fmul contract float %134, %136
  %138 = fadd contract float %132, %137
  %139 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 17
  %140 = load float, float addrspace(3)* %139, align 4, !tbaa !5
  %141 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 17, i32 %18
  %142 = load float, float addrspace(3)* %141, align 4, !tbaa !5
  %143 = fmul contract float %140, %142
  %144 = fadd contract float %138, %143
  %145 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 18
  %146 = load float, float addrspace(3)* %145, align 8, !tbaa !5
  %147 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 18, i32 %18
  %148 = load float, float addrspace(3)* %147, align 4, !tbaa !5
  %149 = fmul contract float %146, %148
  %150 = fadd contract float %144, %149
  %151 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 19
  %152 = load float, float addrspace(3)* %151, align 4, !tbaa !5
  %153 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 19, i32 %18
  %154 = load float, float addrspace(3)* %153, align 4, !tbaa !5
  %155 = fmul contract float %152, %154
  %156 = fadd contract float %150, %155
  %157 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 20
  %158 = load float, float addrspace(3)* %157, align 16, !tbaa !5
  %159 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 20, i32 %18
  %160 = load float, float addrspace(3)* %159, align 4, !tbaa !5
  %161 = fmul contract float %158, %160
  %162 = fadd contract float %156, %161
  %163 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 21
  %164 = load float, float addrspace(3)* %163, align 4, !tbaa !5
  %165 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 21, i32 %18
  %166 = load float, float addrspace(3)* %165, align 4, !tbaa !5
  %167 = fmul contract float %164, %166
  %168 = fadd contract float %162, %167
  %169 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 22
  %170 = load float, float addrspace(3)* %169, align 8, !tbaa !5
  %171 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 22, i32 %18
  %172 = load float, float addrspace(3)* %171, align 4, !tbaa !5
  %173 = fmul contract float %170, %172
  %174 = fadd contract float %168, %173
  %175 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 23
  %176 = load float, float addrspace(3)* %175, align 4, !tbaa !5
  %177 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 23, i32 %18
  %178 = load float, float addrspace(3)* %177, align 4, !tbaa !5
  %179 = fmul contract float %176, %178
  %180 = fadd contract float %174, %179
  %181 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 24
  %182 = load float, float addrspace(3)* %181, align 16, !tbaa !5
  %183 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 24, i32 %18
  %184 = load float, float addrspace(3)* %183, align 4, !tbaa !5
  %185 = fmul contract float %182, %184
  %186 = fadd contract float %180, %185
  %187 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 25
  %188 = load float, float addrspace(3)* %187, align 4, !tbaa !5
  %189 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 25, i32 %18
  %190 = load float, float addrspace(3)* %189, align 4, !tbaa !5
  %191 = fmul contract float %188, %190
  %192 = fadd contract float %186, %191
  %193 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 26
  %194 = load float, float addrspace(3)* %193, align 8, !tbaa !5
  %195 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 26, i32 %18
  %196 = load float, float addrspace(3)* %195, align 4, !tbaa !5
  %197 = fmul contract float %194, %196
  %198 = fadd contract float %192, %197
  %199 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 27
  %200 = load float, float addrspace(3)* %199, align 4, !tbaa !5
  %201 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 27, i32 %18
  %202 = load float, float addrspace(3)* %201, align 4, !tbaa !5
  %203 = fmul contract float %200, %202
  %204 = fadd contract float %198, %203
  %205 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 28
  %206 = load float, float addrspace(3)* %205, align 16, !tbaa !5
  %207 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 28, i32 %18
  %208 = load float, float addrspace(3)* %207, align 4, !tbaa !5
  %209 = fmul contract float %206, %208
  %210 = fadd contract float %204, %209
  %211 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 29
  %212 = load float, float addrspace(3)* %211, align 4, !tbaa !5
  %213 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 29, i32 %18
  %214 = load float, float addrspace(3)* %213, align 4, !tbaa !5
  %215 = fmul contract float %212, %214
  %216 = fadd contract float %210, %215
  %217 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 30
  %218 = load float, float addrspace(3)* %217, align 8, !tbaa !5
  %219 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 30, i32 %18
  %220 = load float, float addrspace(3)* %219, align 4, !tbaa !5
  %221 = fmul contract float %218, %220
  %222 = fadd contract float %216, %221
  %223 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_col, i32 0, i32 %12, i32 31
  %224 = load float, float addrspace(3)* %223, align 4, !tbaa !5
  %225 = getelementptr inbounds [32 x [32 x float]], [32 x [32 x float]] addrspace(3)* @_ZZ12lud_internalPfiiE8peri_row, i32 0, i32 31, i32 %18
  %226 = load float, float addrspace(3)* %225, align 4, !tbaa !5
  %227 = fmul contract float %224, %226
  %228 = fadd contract float %222, %227
  %229 = add i64 %20, %29
  %230 = getelementptr inbounds float, float addrspace(1)* %0, i64 %229
  %231 = load float, float addrspace(1)* %230, align 4, !tbaa !5
  %232 = fsub contract float %231, %228
  store float %232, float addrspace(1)* %230, align 4, !tbaa !5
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
!9 = distinct !{!9, !10}
!10 = !{!"llvm.loop.mustprogress"}
!11 = distinct !{!11, !12}
!12 = !{!"llvm.loop.unroll.disable"}
!13 = distinct !{!13, !10}
!14 = distinct !{!14, !12}
!15 = distinct !{!15, !10}
