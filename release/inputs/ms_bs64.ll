; ModuleID = '/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/MS/mergesort.cpp'
source_filename = "/home/chh/v7-results/2026-12-06-release-artifact-flow/published/cgo22ae-darm-benchmarks/benchmarks/MS/mergesort.cpp"
target datalayout = "e-p:64:64-p1:64:64-p2:32:32-p3:32:32-p4:64:64-p5:32:32-p6:32:32-i64:64-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024-v2048:2048-n32:64-S32-A5-ni:7"
target triple = "amdgcn-amd-amdhsa"

%0 = type { %1 addrspace(1)*, %2 addrspace(1)*, %3, i64, i64, i64 }
%1 = type { i64, i64, i32, i32 }
%2 = type { [64 x [8 x i64]] }
%3 = type { i64 }
%4 = type { i64, %3, i64, i32, i32, i64, i64, %5, [2 x i32] }
%5 = type { %6 addrspace(1)* }
%6 = type { %7, [4 x i32], i64, i32, i32, i32, i32, i64, i32, [9 x i32], i64, i32, i32, [4 x i32], i64, i64, i32, i32, [2 x i32], %3, [14 x i32] }
%7 = type { i32, i32, i8 addrspace(1)*, %3, i32, i32, i64 }
%struct.__HIP_Coordinates = type { i8 }
%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z" = type { i8 }
%struct.__HIP_Coordinates.0 = type { i8 }
%"struct.__HIP_Coordinates<__HIP_BlockIdx>::X" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y" = type { i8 }
%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z" = type { i8 }
%struct.dim3 = type { i32, i32, i32 }
%struct.__HIP_ThreadIdx = type { i8 }
%struct.__HIP_BlockIdx = type { i8 }

$_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1XcvjEv = comdat any

$_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1YcvjEv = comdat any

$_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1ZcvjEv = comdat any

$_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1XcvjEv = comdat any

$_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1YcvjEv = comdat any

$_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1ZcvjEv = comdat any

$_ZNK15__HIP_ThreadIdxclEj = comdat any

$_ZNK14__HIP_BlockIdxclEj = comdat any

$_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1xE = comdat any

$_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1yE = comdat any

$_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1zE = comdat any

$_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1xE = comdat any

$_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1yE = comdat any

$_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1zE = comdat any

@.str = private unnamed_addr addrspace(4) constant [47 x i8] c"%s:%u: %s: Device-side assertion `%s' failed.\0A\00", align 1
@_ZL9threadIdx = internal addrspace(4) constant %struct.__HIP_Coordinates undef, align 1
@_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1xE = weak protected addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1yE = weak protected addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1zE = weak protected addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z" undef, comdat, align 1
@_ZL8blockIdx = internal addrspace(4) constant %struct.__HIP_Coordinates.0 undef, align 1
@_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1xE = weak protected addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1yE = weak protected addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y" undef, comdat, align 1
@_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1zE = weak protected addrspace(4) externally_initialized constant %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z" undef, comdat, align 1
@__oclc_wavefrontsize64 = internal local_unnamed_addr addrspace(4) constant i8 1, align 1

; Function Attrs: convergent noinline nounwind mustprogress
define weak hidden void @__assert_fail(i8* %0, i8* %1, i32 %2, i8* %3) #0 {
  %5 = alloca i8*, align 8, addrspace(5)
  %6 = addrspacecast i8* addrspace(5)* %5 to i8**
  %7 = alloca i8*, align 8, addrspace(5)
  %8 = addrspacecast i8* addrspace(5)* %7 to i8**
  %9 = alloca i32, align 4, addrspace(5)
  %10 = addrspacecast i32 addrspace(5)* %9 to i32*
  %11 = alloca i8*, align 8, addrspace(5)
  %12 = addrspacecast i8* addrspace(5)* %11 to i8**
  store i8* %0, i8** %6, align 8
  store i8* %1, i8** %8, align 8
  store i32 %2, i32* %10, align 4
  store i8* %3, i8** %12, align 8
  %13 = load i8*, i8** %8, align 8
  %14 = load i32, i32* %10, align 4
  %15 = load i8*, i8** %12, align 8
  %16 = load i8*, i8** %6, align 8
  %17 = call i64 @__ockl_printf_begin(i64 0)
  br i1 icmp eq (i8* getelementptr inbounds ([47 x i8], [47 x i8]* addrspacecast ([47 x i8] addrspace(4)* @.str to [47 x i8]*), i64 0, i64 0), i8* null), label %27, label %18

18:                                               ; preds = %18, %4
  %19 = phi i8* [ getelementptr inbounds ([47 x i8], [47 x i8]* addrspacecast ([47 x i8] addrspace(4)* @.str to [47 x i8]*), i64 0, i64 0), %4 ], [ %20, %18 ]
  %20 = getelementptr i8, i8* %19, i64 1
  %21 = load i8, i8* %19, align 1
  %22 = icmp eq i8 %21, 0
  br i1 %22, label %23, label %18

23:                                               ; preds = %18
  %24 = ptrtoint i8* %19 to i64
  %25 = sub i64 %24, ptrtoint ([47 x i8]* addrspacecast ([47 x i8] addrspace(4)* @.str to [47 x i8]*) to i64)
  %26 = add i64 %25, 1
  br label %27

27:                                               ; preds = %23, %4
  %28 = phi i64 [ %26, %23 ], [ 0, %4 ]
  %29 = call i64 @__ockl_printf_append_string_n(i64 %17, i8* getelementptr inbounds ([47 x i8], [47 x i8]* addrspacecast ([47 x i8] addrspace(4)* @.str to [47 x i8]*), i64 0, i64 0), i64 %28, i32 0)
  %30 = icmp eq i8* %13, null
  br i1 %30, label %41, label %31

31:                                               ; preds = %31, %27
  %32 = phi i8* [ %13, %27 ], [ %33, %31 ]
  %33 = getelementptr i8, i8* %32, i64 1
  %34 = load i8, i8* %32, align 1
  %35 = icmp eq i8 %34, 0
  br i1 %35, label %36, label %31

36:                                               ; preds = %31
  %37 = ptrtoint i8* %13 to i64
  %38 = ptrtoint i8* %32 to i64
  %39 = sub i64 %38, %37
  %40 = add i64 %39, 1
  br label %41

41:                                               ; preds = %36, %27
  %42 = phi i64 [ %40, %36 ], [ 0, %27 ]
  %43 = call i64 @__ockl_printf_append_string_n(i64 %29, i8* %13, i64 %42, i32 0)
  %44 = zext i32 %14 to i64
  %45 = call i64 @__ockl_printf_append_args(i64 %43, i32 1, i64 %44, i64 0, i64 0, i64 0, i64 0, i64 0, i64 0, i32 0)
  %46 = icmp eq i8* %15, null
  br i1 %46, label %57, label %47

47:                                               ; preds = %47, %41
  %48 = phi i8* [ %15, %41 ], [ %49, %47 ]
  %49 = getelementptr i8, i8* %48, i64 1
  %50 = load i8, i8* %48, align 1
  %51 = icmp eq i8 %50, 0
  br i1 %51, label %52, label %47

52:                                               ; preds = %47
  %53 = ptrtoint i8* %15 to i64
  %54 = ptrtoint i8* %48 to i64
  %55 = sub i64 %54, %53
  %56 = add i64 %55, 1
  br label %57

57:                                               ; preds = %52, %41
  %58 = phi i64 [ %56, %52 ], [ 0, %41 ]
  %59 = call i64 @__ockl_printf_append_string_n(i64 %45, i8* %15, i64 %58, i32 0)
  %60 = icmp eq i8* %16, null
  br i1 %60, label %71, label %61

61:                                               ; preds = %61, %57
  %62 = phi i8* [ %16, %57 ], [ %63, %61 ]
  %63 = getelementptr i8, i8* %62, i64 1
  %64 = load i8, i8* %62, align 1
  %65 = icmp eq i8 %64, 0
  br i1 %65, label %66, label %61

66:                                               ; preds = %61
  %67 = ptrtoint i8* %16 to i64
  %68 = ptrtoint i8* %62 to i64
  %69 = sub i64 %68, %67
  %70 = add i64 %69, 1
  br label %71

71:                                               ; preds = %66, %57
  %72 = phi i64 [ %70, %66 ], [ 0, %57 ]
  %73 = call i64 @__ockl_printf_append_string_n(i64 %59, i8* %16, i64 %72, i32 1)
  %74 = trunc i64 %73 to i32
  call void @llvm.trap()
  ret void
}

; Function Attrs: cold noreturn nounwind
declare void @llvm.trap() #1

; Function Attrs: convergent noinline nounwind mustprogress
define weak hidden void @__assertfail(i8* %0, i8* %1, i32 %2, i8* %3, i64 %4) #0 {
  %6 = alloca i8*, align 8, addrspace(5)
  %7 = addrspacecast i8* addrspace(5)* %6 to i8**
  %8 = alloca i8*, align 8, addrspace(5)
  %9 = addrspacecast i8* addrspace(5)* %8 to i8**
  %10 = alloca i32, align 4, addrspace(5)
  %11 = addrspacecast i32 addrspace(5)* %10 to i32*
  %12 = alloca i8*, align 8, addrspace(5)
  %13 = addrspacecast i8* addrspace(5)* %12 to i8**
  %14 = alloca i64, align 8, addrspace(5)
  %15 = addrspacecast i64 addrspace(5)* %14 to i64*
  store i8* %0, i8** %7, align 8
  store i8* %1, i8** %9, align 8
  store i32 %2, i32* %11, align 4
  store i8* %3, i8** %13, align 8
  store i64 %4, i64* %15, align 8
  call void @llvm.trap()
  ret void
}

; Function Attrs: convergent noinline nounwind mustprogress
define hidden i32 @_Z6getIdxP4dim3S0_(%struct.dim3* %0, %struct.dim3* %1) #2 {
  %3 = alloca i32, align 4, addrspace(5)
  %4 = addrspacecast i32 addrspace(5)* %3 to i32*
  %5 = alloca %struct.dim3*, align 8, addrspace(5)
  %6 = addrspacecast %struct.dim3* addrspace(5)* %5 to %struct.dim3**
  %7 = alloca %struct.dim3*, align 8, addrspace(5)
  %8 = addrspacecast %struct.dim3* addrspace(5)* %7 to %struct.dim3**
  %9 = alloca i32, align 4, addrspace(5)
  %10 = addrspacecast i32 addrspace(5)* %9 to i32*
  store %struct.dim3* %0, %struct.dim3** %6, align 8
  store %struct.dim3* %1, %struct.dim3** %8, align 8
  %11 = call i32 @_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1XcvjEv(%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"* nonnull dereferenceable(1) addrspacecast (%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X" addrspace(4)* @_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1xE to %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"*)) #17
  %12 = call i32 @_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1YcvjEv(%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"* nonnull dereferenceable(1) addrspacecast (%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y" addrspace(4)* @_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1yE to %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"*)) #17
  %13 = load %struct.dim3*, %struct.dim3** %6, align 8
  %14 = getelementptr inbounds %struct.dim3, %struct.dim3* %13, i32 0, i32 0
  %15 = load i32, i32* %14, align 4
  store i32 %15, i32* %10, align 4
  %16 = mul i32 %12, %15
  %17 = add i32 %11, %16
  %18 = call i32 @_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1ZcvjEv(%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"* nonnull dereferenceable(1) addrspacecast (%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z" addrspace(4)* @_ZN17__HIP_CoordinatesI15__HIP_ThreadIdxE1zE to %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"*)) #17
  %19 = load %struct.dim3*, %struct.dim3** %6, align 8
  %20 = getelementptr inbounds %struct.dim3, %struct.dim3* %19, i32 0, i32 1
  %21 = load i32, i32* %20, align 4
  %22 = load i32, i32* %10, align 4
  %23 = mul i32 %22, %21
  store i32 %23, i32* %10, align 4
  %24 = mul i32 %18, %23
  %25 = add i32 %17, %24
  %26 = call i32 @_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1XcvjEv(%"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"* nonnull dereferenceable(1) addrspacecast (%"struct.__HIP_Coordinates<__HIP_BlockIdx>::X" addrspace(4)* @_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1xE to %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"*)) #17
  %27 = load %struct.dim3*, %struct.dim3** %6, align 8
  %28 = getelementptr inbounds %struct.dim3, %struct.dim3* %27, i32 0, i32 2
  %29 = load i32, i32* %28, align 4
  %30 = load i32, i32* %10, align 4
  %31 = mul i32 %30, %29
  store i32 %31, i32* %10, align 4
  %32 = mul i32 %26, %31
  %33 = add i32 %25, %32
  %34 = call i32 @_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1YcvjEv(%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"* nonnull dereferenceable(1) addrspacecast (%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y" addrspace(4)* @_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1yE to %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"*)) #17
  %35 = load %struct.dim3*, %struct.dim3** %8, align 8
  %36 = getelementptr inbounds %struct.dim3, %struct.dim3* %35, i32 0, i32 2
  %37 = load i32, i32* %36, align 4
  %38 = load i32, i32* %10, align 4
  %39 = mul i32 %38, %37
  store i32 %39, i32* %10, align 4
  %40 = mul i32 %34, %39
  %41 = add i32 %33, %40
  %42 = call i32 @_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1ZcvjEv(%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"* nonnull dereferenceable(1) addrspacecast (%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z" addrspace(4)* @_ZN17__HIP_CoordinatesI14__HIP_BlockIdxE1zE to %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"*)) #17
  %43 = load %struct.dim3*, %struct.dim3** %8, align 8
  %44 = getelementptr inbounds %struct.dim3, %struct.dim3* %43, i32 0, i32 1
  %45 = load i32, i32* %44, align 4
  %46 = load i32, i32* %10, align 4
  %47 = mul i32 %46, %45
  store i32 %47, i32* %10, align 4
  %48 = mul i32 %42, %47
  %49 = add i32 %41, %48
  ret i32 %49
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1XcvjEv(%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"* nonnull dereferenceable(1) %0) #2 comdat align 2 {
  %2 = alloca i32, align 4, addrspace(5)
  %3 = addrspacecast i32 addrspace(5)* %2 to i32*
  %4 = alloca %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"*, align 8, addrspace(5)
  %5 = addrspacecast %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"* addrspace(5)* %4 to %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"**
  %6 = alloca %struct.__HIP_ThreadIdx, align 1, addrspace(5)
  %7 = addrspacecast %struct.__HIP_ThreadIdx addrspace(5)* %6 to %struct.__HIP_ThreadIdx*
  store %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"* %0, %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"** %5, align 8
  %8 = load %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"*, %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::X"** %5, align 8
  %9 = call i32 @_ZNK15__HIP_ThreadIdxclEj(%struct.__HIP_ThreadIdx* nonnull dereferenceable(1) %7, i32 0) #17
  ret i32 %9
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1YcvjEv(%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"* nonnull dereferenceable(1) %0) #2 comdat align 2 {
  %2 = alloca i32, align 4, addrspace(5)
  %3 = addrspacecast i32 addrspace(5)* %2 to i32*
  %4 = alloca %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"*, align 8, addrspace(5)
  %5 = addrspacecast %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"* addrspace(5)* %4 to %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"**
  %6 = alloca %struct.__HIP_ThreadIdx, align 1, addrspace(5)
  %7 = addrspacecast %struct.__HIP_ThreadIdx addrspace(5)* %6 to %struct.__HIP_ThreadIdx*
  store %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"* %0, %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"** %5, align 8
  %8 = load %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"*, %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Y"** %5, align 8
  %9 = call i32 @_ZNK15__HIP_ThreadIdxclEj(%struct.__HIP_ThreadIdx* nonnull dereferenceable(1) %7, i32 1) #17
  ret i32 %9
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK17__HIP_CoordinatesI15__HIP_ThreadIdxE1ZcvjEv(%"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"* nonnull dereferenceable(1) %0) #2 comdat align 2 {
  %2 = alloca i32, align 4, addrspace(5)
  %3 = addrspacecast i32 addrspace(5)* %2 to i32*
  %4 = alloca %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"*, align 8, addrspace(5)
  %5 = addrspacecast %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"* addrspace(5)* %4 to %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"**
  %6 = alloca %struct.__HIP_ThreadIdx, align 1, addrspace(5)
  %7 = addrspacecast %struct.__HIP_ThreadIdx addrspace(5)* %6 to %struct.__HIP_ThreadIdx*
  store %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"* %0, %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"** %5, align 8
  %8 = load %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"*, %"struct.__HIP_Coordinates<__HIP_ThreadIdx>::Z"** %5, align 8
  %9 = call i32 @_ZNK15__HIP_ThreadIdxclEj(%struct.__HIP_ThreadIdx* nonnull dereferenceable(1) %7, i32 2) #17
  ret i32 %9
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1XcvjEv(%"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"* nonnull dereferenceable(1) %0) #2 comdat align 2 {
  %2 = alloca i32, align 4, addrspace(5)
  %3 = addrspacecast i32 addrspace(5)* %2 to i32*
  %4 = alloca %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"*, align 8, addrspace(5)
  %5 = addrspacecast %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"* addrspace(5)* %4 to %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"**
  %6 = alloca %struct.__HIP_BlockIdx, align 1, addrspace(5)
  %7 = addrspacecast %struct.__HIP_BlockIdx addrspace(5)* %6 to %struct.__HIP_BlockIdx*
  store %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"* %0, %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"** %5, align 8
  %8 = load %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"*, %"struct.__HIP_Coordinates<__HIP_BlockIdx>::X"** %5, align 8
  %9 = call i32 @_ZNK14__HIP_BlockIdxclEj(%struct.__HIP_BlockIdx* nonnull dereferenceable(1) %7, i32 0) #17
  ret i32 %9
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1YcvjEv(%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"* nonnull dereferenceable(1) %0) #2 comdat align 2 {
  %2 = alloca i32, align 4, addrspace(5)
  %3 = addrspacecast i32 addrspace(5)* %2 to i32*
  %4 = alloca %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"*, align 8, addrspace(5)
  %5 = addrspacecast %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"* addrspace(5)* %4 to %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"**
  %6 = alloca %struct.__HIP_BlockIdx, align 1, addrspace(5)
  %7 = addrspacecast %struct.__HIP_BlockIdx addrspace(5)* %6 to %struct.__HIP_BlockIdx*
  store %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"* %0, %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"** %5, align 8
  %8 = load %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"*, %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Y"** %5, align 8
  %9 = call i32 @_ZNK14__HIP_BlockIdxclEj(%struct.__HIP_BlockIdx* nonnull dereferenceable(1) %7, i32 1) #17
  ret i32 %9
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK17__HIP_CoordinatesI14__HIP_BlockIdxE1ZcvjEv(%"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"* nonnull dereferenceable(1) %0) #2 comdat align 2 {
  %2 = alloca i32, align 4, addrspace(5)
  %3 = addrspacecast i32 addrspace(5)* %2 to i32*
  %4 = alloca %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"*, align 8, addrspace(5)
  %5 = addrspacecast %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"* addrspace(5)* %4 to %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"**
  %6 = alloca %struct.__HIP_BlockIdx, align 1, addrspace(5)
  %7 = addrspacecast %struct.__HIP_BlockIdx addrspace(5)* %6 to %struct.__HIP_BlockIdx*
  store %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"* %0, %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"** %5, align 8
  %8 = load %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"*, %"struct.__HIP_Coordinates<__HIP_BlockIdx>::Z"** %5, align 8
  %9 = call i32 @_ZNK14__HIP_BlockIdxclEj(%struct.__HIP_BlockIdx* nonnull dereferenceable(1) %7, i32 2) #17
  ret i32 %9
}

; Function Attrs: convergent noinline norecurse nounwind mustprogress
define protected amdgpu_kernel void @_Z13gpu_mergesortPlS_lllP4dim3S1_(i64 addrspace(1)* %0, i64 addrspace(1)* %1, i64 %2, i64 %3, i64 %4, %struct.dim3 addrspace(1)* %5, %struct.dim3 addrspace(1)* %6) #3 {
  %8 = alloca i64*, align 8, addrspace(5)
  %9 = addrspacecast i64* addrspace(5)* %8 to i64**
  %10 = alloca i64*, align 8, addrspace(5)
  %11 = addrspacecast i64* addrspace(5)* %10 to i64**
  %12 = alloca %struct.dim3*, align 8, addrspace(5)
  %13 = addrspacecast %struct.dim3* addrspace(5)* %12 to %struct.dim3**
  %14 = alloca %struct.dim3*, align 8, addrspace(5)
  %15 = addrspacecast %struct.dim3* addrspace(5)* %14 to %struct.dim3**
  %16 = alloca i64*, align 8, addrspace(5)
  %17 = addrspacecast i64* addrspace(5)* %16 to i64**
  %18 = alloca i64*, align 8, addrspace(5)
  %19 = addrspacecast i64* addrspace(5)* %18 to i64**
  %20 = alloca i64, align 8, addrspace(5)
  %21 = addrspacecast i64 addrspace(5)* %20 to i64*
  %22 = alloca i64, align 8, addrspace(5)
  %23 = addrspacecast i64 addrspace(5)* %22 to i64*
  %24 = alloca i64, align 8, addrspace(5)
  %25 = addrspacecast i64 addrspace(5)* %24 to i64*
  %26 = alloca %struct.dim3*, align 8, addrspace(5)
  %27 = addrspacecast %struct.dim3* addrspace(5)* %26 to %struct.dim3**
  %28 = alloca %struct.dim3*, align 8, addrspace(5)
  %29 = addrspacecast %struct.dim3* addrspace(5)* %28 to %struct.dim3**
  %30 = alloca i32, align 4, addrspace(5)
  %31 = addrspacecast i32 addrspace(5)* %30 to i32*
  %32 = alloca i64, align 8, addrspace(5)
  %33 = addrspacecast i64 addrspace(5)* %32 to i64*
  %34 = alloca i64, align 8, addrspace(5)
  %35 = addrspacecast i64 addrspace(5)* %34 to i64*
  %36 = alloca i64, align 8, addrspace(5)
  %37 = addrspacecast i64 addrspace(5)* %36 to i64*
  %38 = alloca i64, align 8, addrspace(5)
  %39 = addrspacecast i64 addrspace(5)* %38 to i64*
  %40 = alloca i64, align 8, addrspace(5)
  %41 = addrspacecast i64 addrspace(5)* %40 to i64*
  %42 = alloca i64, align 8, addrspace(5)
  %43 = addrspacecast i64 addrspace(5)* %42 to i64*
  %44 = alloca i64, align 8, addrspace(5)
  %45 = addrspacecast i64 addrspace(5)* %44 to i64*
  %46 = alloca i8, align 1, addrspace(5)
  %47 = addrspacecast i8 addrspace(5)* %46 to i8*
  %48 = addrspacecast i64 addrspace(1)* %0 to i64*
  store i64* %48, i64** %9, align 8
  %49 = load i64*, i64** %9, align 8
  %50 = addrspacecast i64 addrspace(1)* %1 to i64*
  store i64* %50, i64** %11, align 8
  %51 = load i64*, i64** %11, align 8
  %52 = addrspacecast %struct.dim3 addrspace(1)* %5 to %struct.dim3*
  store %struct.dim3* %52, %struct.dim3** %13, align 8
  %53 = load %struct.dim3*, %struct.dim3** %13, align 8
  %54 = addrspacecast %struct.dim3 addrspace(1)* %6 to %struct.dim3*
  store %struct.dim3* %54, %struct.dim3** %15, align 8
  %55 = load %struct.dim3*, %struct.dim3** %15, align 8
  store i64* %49, i64** %17, align 8
  store i64* %51, i64** %19, align 8
  store i64 %2, i64* %21, align 8
  store i64 %3, i64* %23, align 8
  store i64 %4, i64* %25, align 8
  store %struct.dim3* %53, %struct.dim3** %27, align 8
  store %struct.dim3* %55, %struct.dim3** %29, align 8
  %56 = load %struct.dim3*, %struct.dim3** %27, align 8
  %57 = load %struct.dim3*, %struct.dim3** %29, align 8
  %58 = call i32 @_Z6getIdxP4dim3S0_(%struct.dim3* %56, %struct.dim3* %57) #17
  store i32 %58, i32* %31, align 4
  %59 = load i64, i64* %23, align 8
  %60 = load i32, i32* %31, align 4
  %61 = zext i32 %60 to i64
  %62 = mul nsw i64 %59, %61
  %63 = load i64, i64* %25, align 8
  %64 = mul nsw i64 %62, %63
  store i64 %64, i64* %33, align 8
  store i64 0, i64* %39, align 8
  br label %65

65:                                               ; preds = %163, %7
  %66 = load i64, i64* %39, align 8
  %67 = load i64, i64* %25, align 8
  %68 = icmp slt i64 %66, %67
  br i1 %68, label %69, label %166

69:                                               ; preds = %65
  %70 = load i64, i64* %33, align 8
  %71 = load i64, i64* %21, align 8
  %72 = icmp sge i64 %70, %71
  br i1 %72, label %73, label %74

73:                                               ; preds = %69
  br label %166

74:                                               ; preds = %69
  %75 = load i64, i64* %33, align 8
  %76 = load i64, i64* %23, align 8
  %77 = ashr i64 %76, 1
  %78 = add nsw i64 %75, %77
  %79 = load i64, i64* %21, align 8
  %80 = icmp slt i64 %78, %79
  br i1 %80, label %81, label %86

81:                                               ; preds = %74
  %82 = load i64, i64* %33, align 8
  %83 = load i64, i64* %23, align 8
  %84 = ashr i64 %83, 1
  %85 = add nsw i64 %82, %84
  br label %88

86:                                               ; preds = %74
  %87 = load i64, i64* %21, align 8
  br label %88

88:                                               ; preds = %86, %81
  %89 = phi i64 [ %85, %81 ], [ %87, %86 ]
  store i64 %89, i64* %35, align 8
  %90 = load i64, i64* %33, align 8
  %91 = load i64, i64* %23, align 8
  %92 = add nsw i64 %90, %91
  %93 = load i64, i64* %21, align 8
  %94 = icmp slt i64 %92, %93
  br i1 %94, label %95, label %99

95:                                               ; preds = %88
  %96 = load i64, i64* %33, align 8
  %97 = load i64, i64* %23, align 8
  %98 = add nsw i64 %96, %97
  br label %101

99:                                               ; preds = %88
  %100 = load i64, i64* %21, align 8
  br label %101

101:                                              ; preds = %99, %95
  %102 = phi i64 [ %98, %95 ], [ %100, %99 ]
  store i64 %102, i64* %37, align 8
  %103 = load i64, i64* %33, align 8
  store i64 %103, i64* %41, align 8
  %104 = load i64, i64* %35, align 8
  store i64 %104, i64* %43, align 8
  %105 = load i64, i64* %33, align 8
  store i64 %105, i64* %45, align 8
  br label %106

106:                                              ; preds = %156, %101
  %107 = load i64, i64* %45, align 8
  %108 = load i64, i64* %37, align 8
  %109 = icmp slt i64 %107, %108
  br i1 %109, label %110, label %159

110:                                              ; preds = %106
  %111 = load i64, i64* %41, align 8
  %112 = load i64, i64* %35, align 8
  %113 = icmp slt i64 %111, %112
  br i1 %113, label %114, label %130

114:                                              ; preds = %110
  %115 = load i64, i64* %43, align 8
  %116 = load i64, i64* %37, align 8
  %117 = icmp sge i64 %115, %116
  br i1 %117, label %128, label %118

118:                                              ; preds = %114
  %119 = load i64*, i64** %17, align 8
  %120 = load i64, i64* %41, align 8
  %121 = getelementptr inbounds i64, i64* %119, i64 %120
  %122 = load i64, i64* %121, align 8
  %123 = load i64*, i64** %17, align 8
  %124 = load i64, i64* %43, align 8
  %125 = getelementptr inbounds i64, i64* %123, i64 %124
  %126 = load i64, i64* %125, align 8
  %127 = icmp slt i64 %122, %126
  br label %128

128:                                              ; preds = %118, %114
  %129 = phi i1 [ true, %114 ], [ %127, %118 ]
  br label %130

130:                                              ; preds = %128, %110
  %131 = phi i1 [ false, %110 ], [ %129, %128 ]
  %132 = zext i1 %131 to i8
  store i8 %132, i8* %47, align 1
  %133 = load i8, i8* %47, align 1
  %134 = trunc i8 %133 to i1
  br i1 %134, label %135, label %145

135:                                              ; preds = %130
  %136 = load i64*, i64** %17, align 8
  %137 = load i64, i64* %41, align 8
  %138 = getelementptr inbounds i64, i64* %136, i64 %137
  %139 = load i64, i64* %138, align 8
  %140 = load i64*, i64** %19, align 8
  %141 = load i64, i64* %45, align 8
  %142 = getelementptr inbounds i64, i64* %140, i64 %141
  store i64 %139, i64* %142, align 8
  %143 = load i64, i64* %41, align 8
  %144 = add nsw i64 %143, 1
  store i64 %144, i64* %41, align 8
  br label %155

145:                                              ; preds = %130
  %146 = load i64*, i64** %17, align 8
  %147 = load i64, i64* %43, align 8
  %148 = getelementptr inbounds i64, i64* %146, i64 %147
  %149 = load i64, i64* %148, align 8
  %150 = load i64*, i64** %19, align 8
  %151 = load i64, i64* %45, align 8
  %152 = getelementptr inbounds i64, i64* %150, i64 %151
  store i64 %149, i64* %152, align 8
  %153 = load i64, i64* %43, align 8
  %154 = add nsw i64 %153, 1
  store i64 %154, i64* %43, align 8
  br label %155

155:                                              ; preds = %145, %135
  br label %156

156:                                              ; preds = %155
  %157 = load i64, i64* %45, align 8
  %158 = add nsw i64 %157, 1
  store i64 %158, i64* %45, align 8
  br label %106, !llvm.loop !4

159:                                              ; preds = %106
  %160 = load i64, i64* %23, align 8
  %161 = load i64, i64* %33, align 8
  %162 = add nsw i64 %161, %160
  store i64 %162, i64* %33, align 8
  br label %163

163:                                              ; preds = %159
  %164 = load i64, i64* %39, align 8
  %165 = add nsw i64 %164, 1
  store i64 %165, i64* %39, align 8
  br label %65, !llvm.loop !6

166:                                              ; preds = %73, %65
  ret void
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK15__HIP_ThreadIdxclEj(%struct.__HIP_ThreadIdx* nonnull dereferenceable(1) %0, i32 %1) #2 comdat align 2 {
  %3 = alloca i32, align 4, addrspace(5)
  %4 = addrspacecast i32 addrspace(5)* %3 to i32*
  %5 = alloca %struct.__HIP_ThreadIdx*, align 8, addrspace(5)
  %6 = addrspacecast %struct.__HIP_ThreadIdx* addrspace(5)* %5 to %struct.__HIP_ThreadIdx**
  %7 = alloca i32, align 4, addrspace(5)
  %8 = addrspacecast i32 addrspace(5)* %7 to i32*
  store %struct.__HIP_ThreadIdx* %0, %struct.__HIP_ThreadIdx** %6, align 8
  store i32 %1, i32* %8, align 4
  %9 = load %struct.__HIP_ThreadIdx*, %struct.__HIP_ThreadIdx** %6, align 8
  %10 = load i32, i32* %8, align 4
  %11 = call i64 @__ockl_get_local_id(i32 %10) #18
  %12 = trunc i64 %11 to i32
  ret i32 %12
}

; Function Attrs: convergent noinline nounwind mustprogress
define linkonce_odr hidden i32 @_ZNK14__HIP_BlockIdxclEj(%struct.__HIP_BlockIdx* nonnull dereferenceable(1) %0, i32 %1) #2 comdat align 2 {
  %3 = alloca i32, align 4, addrspace(5)
  %4 = addrspacecast i32 addrspace(5)* %3 to i32*
  %5 = alloca %struct.__HIP_BlockIdx*, align 8, addrspace(5)
  %6 = addrspacecast %struct.__HIP_BlockIdx* addrspace(5)* %5 to %struct.__HIP_BlockIdx**
  %7 = alloca i32, align 4, addrspace(5)
  %8 = addrspacecast i32 addrspace(5)* %7 to i32*
  store %struct.__HIP_BlockIdx* %0, %struct.__HIP_BlockIdx** %6, align 8
  store i32 %1, i32* %8, align 4
  %9 = load %struct.__HIP_BlockIdx*, %struct.__HIP_BlockIdx** %6, align 8
  %10 = load i32, i32* %8, align 4
  %11 = call i64 @__ockl_get_group_id(i32 %10) #18
  %12 = trunc i64 %11 to i32
  ret i32 %12
}

; Function Attrs: convergent norecurse nounwind
define internal i64 @__ockl_printf_begin(i64 %0) #4 {
  %2 = tail call <2 x i64> @__ockl_hostcall_preview(i32 2, i64 33, i64 0, i64 0, i64 0, i64 0, i64 0, i64 0, i64 0) #17
  %3 = extractelement <2 x i64> %2, i64 0
  ret i64 %3
}

; Function Attrs: convergent norecurse nounwind
define internal <2 x i64> @__ockl_hostcall_preview(i32 %0, i64 %1, i64 %2, i64 %3, i64 %4, i64 %5, i64 %6, i64 %7, i64 %8) local_unnamed_addr #4 {
  %10 = tail call i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr()
  %11 = getelementptr inbounds i8, i8 addrspace(4)* %10, i64 24
  %12 = bitcast i8 addrspace(4)* %11 to i64 addrspace(4)*
  %13 = load i64, i64 addrspace(4)* %12, align 8, !tbaa !7
  %14 = inttoptr i64 %13 to i8*
  %15 = tail call <2 x i64> @__ockl_hostcall_internal(i8* %14, i32 %0, i64 %1, i64 %2, i64 %3, i64 %4, i64 %5, i64 %6, i64 %7, i64 %8) #17
  ret <2 x i64> %15
}

; Function Attrs: nounwind readnone speculatable willreturn
declare align 4 i8 addrspace(4)* @llvm.amdgcn.implicitarg.ptr() #5

; Function Attrs: convergent noinline norecurse nounwind optnone
define internal <2 x i64> @__ockl_hostcall_internal(i8* %0, i32 %1, i64 %2, i64 %3, i64 %4, i64 %5, i64 %6, i64 %7, i64 %8, i64 %9) local_unnamed_addr #6 {
  %11 = alloca i8*, align 8, addrspace(5)
  %12 = alloca i32, align 4, addrspace(5)
  %13 = alloca i64, align 8, addrspace(5)
  %14 = alloca i64, align 8, addrspace(5)
  %15 = alloca i64, align 8, addrspace(5)
  %16 = alloca i64, align 8, addrspace(5)
  %17 = alloca i64, align 8, addrspace(5)
  %18 = alloca i64, align 8, addrspace(5)
  %19 = alloca i64, align 8, addrspace(5)
  %20 = alloca i64, align 8, addrspace(5)
  %21 = alloca i32, align 4, addrspace(5)
  %22 = alloca i32, align 4, addrspace(5)
  %23 = alloca %0 addrspace(1)*, align 8, addrspace(5)
  %24 = alloca i64, align 8, addrspace(5)
  %25 = alloca %1 addrspace(1)*, align 8, addrspace(5)
  %26 = alloca %2 addrspace(1)*, align 8, addrspace(5)
  %27 = alloca <2 x i64>, align 16, addrspace(5)
  store i8* %0, i8* addrspace(5)* %11, align 8, !tbaa !11
  store i32 %1, i32 addrspace(5)* %12, align 4, !tbaa !13
  store i64 %2, i64 addrspace(5)* %13, align 8, !tbaa !7
  store i64 %3, i64 addrspace(5)* %14, align 8, !tbaa !7
  store i64 %4, i64 addrspace(5)* %15, align 8, !tbaa !7
  store i64 %5, i64 addrspace(5)* %16, align 8, !tbaa !7
  store i64 %6, i64 addrspace(5)* %17, align 8, !tbaa !7
  store i64 %7, i64 addrspace(5)* %18, align 8, !tbaa !7
  store i64 %8, i64 addrspace(5)* %19, align 8, !tbaa !7
  store i64 %9, i64 addrspace(5)* %20, align 8, !tbaa !7
  %28 = bitcast i32 addrspace(5)* %21 to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 4, i8 addrspace(5)* %28) #13
  %29 = call i32 @llvm.amdgcn.mbcnt.lo(i32 -1, i32 0) #13
  %30 = call i32 @llvm.amdgcn.mbcnt.hi(i32 -1, i32 %29) #13
  store i32 %30, i32 addrspace(5)* %21, align 4, !tbaa !13
  %31 = load i32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %32 = call fastcc i32 @0(i32 %31) #19
  store i32 %32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %33 = bitcast i32 addrspace(5)* %22 to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 4, i8 addrspace(5)* %33) #13
  %34 = load i32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %35 = call i32 @llvm.amdgcn.readfirstlane(i32 %34)
  store i32 %35, i32 addrspace(5)* %22, align 4, !tbaa !13
  %36 = bitcast %0 addrspace(1)* addrspace(5)* %23 to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 8, i8 addrspace(5)* %36) #13
  %37 = load i8*, i8* addrspace(5)* %11, align 8, !tbaa !11
  %38 = addrspacecast i8* %37 to %0 addrspace(1)*
  store %0 addrspace(1)* %38, %0 addrspace(1)* addrspace(5)* %23, align 8, !tbaa !11
  %39 = bitcast i64 addrspace(5)* %24 to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 8, i8 addrspace(5)* %39) #13
  %40 = load %0 addrspace(1)*, %0 addrspace(1)* addrspace(5)* %23, align 8, !tbaa !11
  %41 = load i32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %42 = load i32, i32 addrspace(5)* %22, align 4, !tbaa !13
  %43 = call fastcc i64 @1(%0 addrspace(1)* %40, i32 %41, i32 %42) #19
  store i64 %43, i64 addrspace(5)* %24, align 8, !tbaa !7
  %44 = bitcast %1 addrspace(1)* addrspace(5)* %25 to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 8, i8 addrspace(5)* %44) #13
  %45 = load %0 addrspace(1)*, %0 addrspace(1)* addrspace(5)* %23, align 8, !tbaa !11
  %46 = load i64, i64 addrspace(5)* %24, align 8, !tbaa !7
  %47 = getelementptr %0, %0 addrspace(1)* %45, i64 0, i32 0
  %48 = load %1 addrspace(1)*, %1 addrspace(1)* addrspace(1)* %47, align 8, !tbaa !15
  %49 = getelementptr %0, %0 addrspace(1)* %45, i64 0, i32 5
  %50 = load i64, i64 addrspace(1)* %49, align 8, !tbaa !18
  %51 = call fastcc %1 addrspace(1)* @2(%1 addrspace(1)* %48, i64 %50, i64 %46) #19
  store %1 addrspace(1)* %51, %1 addrspace(1)* addrspace(5)* %25, align 8, !tbaa !11
  %52 = bitcast %2 addrspace(1)* addrspace(5)* %26 to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 8, i8 addrspace(5)* %52) #13
  %53 = load %0 addrspace(1)*, %0 addrspace(1)* addrspace(5)* %23, align 8, !tbaa !11
  %54 = load i64, i64 addrspace(5)* %24, align 8, !tbaa !7
  %55 = getelementptr %0, %0 addrspace(1)* %53, i64 0, i32 1
  %56 = load %2 addrspace(1)*, %2 addrspace(1)* addrspace(1)* %55, align 8, !tbaa !19
  %57 = getelementptr %0, %0 addrspace(1)* %53, i64 0, i32 5
  %58 = load i64, i64 addrspace(1)* %57, align 8, !tbaa !18
  %59 = call fastcc %2 addrspace(1)* @3(%2 addrspace(1)* %56, i64 %58, i64 %54) #19
  store %2 addrspace(1)* %59, %2 addrspace(1)* addrspace(5)* %26, align 8, !tbaa !11
  %60 = load %1 addrspace(1)*, %1 addrspace(1)* addrspace(5)* %25, align 8, !tbaa !11
  %61 = load %2 addrspace(1)*, %2 addrspace(1)* addrspace(5)* %26, align 8, !tbaa !11
  %62 = load i32, i32 addrspace(5)* %12, align 4, !tbaa !13
  %63 = load i64, i64 addrspace(5)* %13, align 8, !tbaa !7
  %64 = load i64, i64 addrspace(5)* %14, align 8, !tbaa !7
  %65 = load i64, i64 addrspace(5)* %15, align 8, !tbaa !7
  %66 = load i64, i64 addrspace(5)* %16, align 8, !tbaa !7
  %67 = load i64, i64 addrspace(5)* %17, align 8, !tbaa !7
  %68 = load i64, i64 addrspace(5)* %18, align 8, !tbaa !7
  %69 = load i64, i64 addrspace(5)* %19, align 8, !tbaa !7
  %70 = load i64, i64 addrspace(5)* %20, align 8, !tbaa !7
  %71 = load i32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %72 = load i32, i32 addrspace(5)* %22, align 4, !tbaa !13
  call fastcc void @4(%1 addrspace(1)* %60, %2 addrspace(1)* %61, i32 %62, i64 %63, i64 %64, i64 %65, i64 %66, i64 %67, i64 %68, i64 %69, i64 %70, i32 %71, i32 %72) #19
  %73 = load %0 addrspace(1)*, %0 addrspace(1)* addrspace(5)* %23, align 8, !tbaa !11
  %74 = load i64, i64 addrspace(5)* %24, align 8, !tbaa !7
  %75 = load i32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %76 = load i32, i32 addrspace(5)* %22, align 4, !tbaa !13
  call fastcc void @5(%0 addrspace(1)* %73, i64 %74, i32 %75, i32 %76) #19
  %77 = bitcast <2 x i64> addrspace(5)* %27 to i8 addrspace(5)*
  call void @llvm.lifetime.start.p5i8(i64 16, i8 addrspace(5)* %77) #13
  %78 = load %1 addrspace(1)*, %1 addrspace(1)* addrspace(5)* %25, align 8, !tbaa !11
  %79 = load %2 addrspace(1)*, %2 addrspace(1)* addrspace(5)* %26, align 8, !tbaa !11
  %80 = load i32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %81 = load i32, i32 addrspace(5)* %22, align 4, !tbaa !13
  %82 = call fastcc <2 x i64> @6(%1 addrspace(1)* %78, %2 addrspace(1)* %79, i32 %80, i32 %81) #19
  store <2 x i64> %82, <2 x i64> addrspace(5)* %27, align 16, !tbaa !20
  %83 = load %0 addrspace(1)*, %0 addrspace(1)* addrspace(5)* %23, align 8, !tbaa !11
  %84 = load i64, i64 addrspace(5)* %24, align 8, !tbaa !7
  %85 = load i32, i32 addrspace(5)* %21, align 4, !tbaa !13
  %86 = load i32, i32 addrspace(5)* %22, align 4, !tbaa !13
  call fastcc void @7(%0 addrspace(1)* %83, i64 %84, i32 %85, i32 %86) #19
  %87 = load <2 x i64>, <2 x i64> addrspace(5)* %27, align 16, !tbaa !20
  %88 = bitcast <2 x i64> addrspace(5)* %27 to i8 addrspace(5)*
  call void @llvm.lifetime.end.p5i8(i64 16, i8 addrspace(5)* %88) #13
  %89 = bitcast %2 addrspace(1)* addrspace(5)* %26 to i8 addrspace(5)*
  call void @llvm.lifetime.end.p5i8(i64 8, i8 addrspace(5)* %89) #13
  %90 = bitcast %1 addrspace(1)* addrspace(5)* %25 to i8 addrspace(5)*
  call void @llvm.lifetime.end.p5i8(i64 8, i8 addrspace(5)* %90) #13
  %91 = bitcast i64 addrspace(5)* %24 to i8 addrspace(5)*
  call void @llvm.lifetime.end.p5i8(i64 8, i8 addrspace(5)* %91) #13
  %92 = bitcast %0 addrspace(1)* addrspace(5)* %23 to i8 addrspace(5)*
  call void @llvm.lifetime.end.p5i8(i64 8, i8 addrspace(5)* %92) #13
  %93 = bitcast i32 addrspace(5)* %22 to i8 addrspace(5)*
  call void @llvm.lifetime.end.p5i8(i64 4, i8 addrspace(5)* %93) #13
  %94 = bitcast i32 addrspace(5)* %21 to i8 addrspace(5)*
  call void @llvm.lifetime.end.p5i8(i64 4, i8 addrspace(5)* %94) #13
  ret <2 x i64> %87
}

; Function Attrs: argmemonly nofree nosync nounwind willreturn
declare void @llvm.lifetime.start.p5i8(i64 immarg, i8 addrspace(5)* nocapture) #7

; Function Attrs: convergent norecurse nounwind
define internal fastcc i32 @0(i32 %0) unnamed_addr #8 {
  %2 = tail call i32 asm sideeffect "; ockl readfirstlane hoisting hack $0", "=v,0"(i32 %0) #17, !srcloc !21
  ret i32 %2
}

; Function Attrs: convergent nounwind readnone willreturn
declare i32 @llvm.amdgcn.readfirstlane(i32) #9

; Function Attrs: convergent norecurse nounwind
define internal fastcc i64 @1(%0 addrspace(1)* nocapture %0, i32 %1, i32 %2) unnamed_addr #8 {
  %4 = icmp eq i32 %1, %2
  br i1 %4, label %5, label %29

5:                                                ; preds = %3
  %6 = getelementptr inbounds %0, %0 addrspace(1)* %0, i64 0, i32 3
  %7 = load atomic i64, i64 addrspace(1)* %6 syncscope("one-as") acquire, align 8
  %8 = getelementptr %0, %0 addrspace(1)* %0, i64 0, i32 0
  %9 = load %1 addrspace(1)*, %1 addrspace(1)* addrspace(1)* %8, align 8, !tbaa !15
  %10 = getelementptr %0, %0 addrspace(1)* %0, i64 0, i32 5
  %11 = load i64, i64 addrspace(1)* %10, align 8, !tbaa !18
  %12 = and i64 %11, %7
  %13 = getelementptr inbounds %1, %1 addrspace(1)* %9, i64 %12, i32 0
  %14 = load atomic i64, i64 addrspace(1)* %13 syncscope("one-as") monotonic, align 8
  %15 = cmpxchg i64 addrspace(1)* %6, i64 %7, i64 %14 syncscope("one-as") acquire monotonic
  %16 = extractvalue { i64, i1 } %15, 1
  br i1 %16, label %29, label %17

17:                                               ; preds = %17, %5
  %18 = phi { i64, i1 } [ %25, %17 ], [ %15, %5 ]
  %19 = extractvalue { i64, i1 } %18, 0
  tail call void @llvm.amdgcn.s.sleep(i32 1) #13
  %20 = load %1 addrspace(1)*, %1 addrspace(1)* addrspace(1)* %8, align 8, !tbaa !15
  %21 = load i64, i64 addrspace(1)* %10, align 8, !tbaa !18
  %22 = and i64 %21, %19
  %23 = getelementptr inbounds %1, %1 addrspace(1)* %20, i64 %22, i32 0
  %24 = load atomic i64, i64 addrspace(1)* %23 syncscope("one-as") monotonic, align 8
  %25 = cmpxchg i64 addrspace(1)* %6, i64 %19, i64 %24 syncscope("one-as") acquire monotonic
  %26 = extractvalue { i64, i1 } %25, 1
  br i1 %26, label %27, label %17

27:                                               ; preds = %17
  %28 = extractvalue { i64, i1 } %18, 0
  br label %29

29:                                               ; preds = %27, %5, %3
  %30 = phi i64 [ 0, %3 ], [ %28, %27 ], [ %7, %5 ]
  %31 = trunc i64 %30 to i32
  %32 = lshr i64 %30, 32
  %33 = trunc i64 %32 to i32
  %34 = tail call i32 @llvm.amdgcn.readfirstlane(i32 %31)
  %35 = tail call i32 @llvm.amdgcn.readfirstlane(i32 %33)
  %36 = zext i32 %35 to i64
  %37 = shl nuw i64 %36, 32
  %38 = zext i32 %34 to i64
  %39 = or i64 %37, %38
  ret i64 %39
}

; Function Attrs: convergent norecurse nounwind readonly
define internal fastcc %1 addrspace(1)* @2(%1 addrspace(1)* %0, i64 %1, i64 %2) unnamed_addr #10 {
  %4 = and i64 %2, %1
  %5 = getelementptr inbounds %1, %1 addrspace(1)* %0, i64 %4
  ret %1 addrspace(1)* %5
}

; Function Attrs: convergent norecurse nounwind readonly
define internal fastcc %2 addrspace(1)* @3(%2 addrspace(1)* %0, i64 %1, i64 %2) unnamed_addr #10 {
  %4 = and i64 %2, %1
  %5 = getelementptr inbounds %2, %2 addrspace(1)* %0, i64 %4
  ret %2 addrspace(1)* %5
}

; Function Attrs: convergent nofree norecurse nounwind
define internal fastcc void @4(%1 addrspace(1)* nocapture %0, %2 addrspace(1)* nocapture %1, i32 %2, i64 %3, i64 %4, i64 %5, i64 %6, i64 %7, i64 %8, i64 %9, i64 %10, i32 %11, i32 %12) unnamed_addr #11 {
  %14 = tail call i64 @llvm.read_register.i64(metadata !22) #19
  %15 = icmp eq i32 %11, %12
  br i1 %15, label %16, label %20

16:                                               ; preds = %13
  %17 = getelementptr inbounds %1, %1 addrspace(1)* %0, i64 0, i32 3
  %18 = getelementptr inbounds %1, %1 addrspace(1)* %0, i64 0, i32 1
  %19 = getelementptr inbounds %1, %1 addrspace(1)* %0, i64 0, i32 2
  store i32 %2, i32 addrspace(1)* %19, align 8, !tbaa !23
  store i64 %14, i64 addrspace(1)* %18, align 8, !tbaa !25
  store i32 1, i32 addrspace(1)* %17, align 4, !tbaa !26
  br label %20

20:                                               ; preds = %16, %13
  %21 = zext i32 %11 to i64
  %22 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 0
  store i64 %3, i64 addrspace(1)* %22, align 8, !tbaa !7
  %23 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 1
  store i64 %4, i64 addrspace(1)* %23, align 8, !tbaa !7
  %24 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 2
  store i64 %5, i64 addrspace(1)* %24, align 8, !tbaa !7
  %25 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 3
  store i64 %6, i64 addrspace(1)* %25, align 8, !tbaa !7
  %26 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 4
  store i64 %7, i64 addrspace(1)* %26, align 8, !tbaa !7
  %27 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 5
  store i64 %8, i64 addrspace(1)* %27, align 8, !tbaa !7
  %28 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 6
  store i64 %9, i64 addrspace(1)* %28, align 8, !tbaa !7
  %29 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %21, i64 7
  store i64 %10, i64 addrspace(1)* %29, align 8, !tbaa !7
  ret void
}

; Function Attrs: convergent norecurse nounwind
define internal fastcc void @5(%0 addrspace(1)* nocapture %0, i64 %1, i32 %2, i32 %3) unnamed_addr #8 {
  %5 = icmp eq i32 %2, %3
  br i1 %5, label %6, label %25

6:                                                ; preds = %4
  %7 = getelementptr inbounds %0, %0 addrspace(1)* %0, i64 0, i32 4
  %8 = load atomic i64, i64 addrspace(1)* %7 syncscope("one-as") monotonic, align 8
  %9 = getelementptr %0, %0 addrspace(1)* %0, i64 0, i32 0
  %10 = load %1 addrspace(1)*, %1 addrspace(1)* addrspace(1)* %9, align 8, !tbaa !15
  %11 = getelementptr %0, %0 addrspace(1)* %0, i64 0, i32 5
  %12 = load i64, i64 addrspace(1)* %11, align 8, !tbaa !18
  %13 = and i64 %12, %1
  %14 = getelementptr inbounds %1, %1 addrspace(1)* %10, i64 %13, i32 0
  store i64 %8, i64 addrspace(1)* %14, align 8, !tbaa !27
  %15 = cmpxchg i64 addrspace(1)* %7, i64 %8, i64 %1 syncscope("one-as") release monotonic
  %16 = extractvalue { i64, i1 } %15, 1
  br i1 %16, label %22, label %17

17:                                               ; preds = %17, %6
  %18 = phi { i64, i1 } [ %20, %17 ], [ %15, %6 ]
  %19 = extractvalue { i64, i1 } %18, 0
  tail call void @llvm.amdgcn.s.sleep(i32 1) #13
  store i64 %19, i64 addrspace(1)* %14, align 8, !tbaa !27
  %20 = cmpxchg i64 addrspace(1)* %7, i64 %19, i64 %1 syncscope("one-as") release monotonic
  %21 = extractvalue { i64, i1 } %20, 1
  br i1 %21, label %22, label %17

22:                                               ; preds = %17, %6
  %23 = getelementptr inbounds %0, %0 addrspace(1)* %0, i64 0, i32 2, i32 0
  %24 = load i64, i64 addrspace(1)* %23, align 8
  tail call void @__ockl_hsa_signal_add(i64 %24, i64 1, i32 3) #17
  br label %25

25:                                               ; preds = %22, %4
  ret void
}

; Function Attrs: convergent norecurse nounwind
define internal fastcc <2 x i64> @6(%1 addrspace(1)* nocapture readonly %0, %2 addrspace(1)* nocapture readonly %1, i32 %2, i32 %3) unnamed_addr #4 {
  %5 = icmp eq i32 %2, %3
  %6 = getelementptr inbounds %1, %1 addrspace(1)* %0, i64 0, i32 3
  br label %7

7:                                                ; preds = %15, %4
  br i1 %5, label %8, label %11

8:                                                ; preds = %7
  %9 = load atomic i32, i32 addrspace(1)* %6 syncscope("one-as") acquire, align 4
  %10 = and i32 %9, 1
  br label %11

11:                                               ; preds = %8, %7
  %12 = phi i32 [ %10, %8 ], [ 1, %7 ]
  %13 = tail call i32 @llvm.amdgcn.readfirstlane(i32 %12)
  %14 = icmp eq i32 %13, 0
  br i1 %14, label %16, label %15

15:                                               ; preds = %11
  tail call void @llvm.amdgcn.s.sleep(i32 1)
  br label %7

16:                                               ; preds = %11
  %17 = zext i32 %2 to i64
  %18 = getelementptr inbounds %2, %2 addrspace(1)* %1, i64 0, i32 0, i64 %17, i64 0
  %19 = bitcast i64 addrspace(1)* %18 to <2 x i64> addrspace(1)*
  %20 = load <2 x i64>, <2 x i64> addrspace(1)* %19, align 8, !tbaa !7
  ret <2 x i64> %20
}

; Function Attrs: convergent norecurse nounwind
define internal fastcc void @7(%0 addrspace(1)* nocapture %0, i64 %1, i32 %2, i32 %3) unnamed_addr #8 {
  %5 = icmp eq i32 %2, %3
  br i1 %5, label %6, label %26

6:                                                ; preds = %4
  %7 = getelementptr %0, %0 addrspace(1)* %0, i64 0, i32 5
  %8 = load i64, i64 addrspace(1)* %7, align 8, !tbaa !18
  %9 = add i64 %8, 1
  %10 = add i64 %9, %1
  %11 = icmp eq i64 %10, 0
  %12 = select i1 %11, i64 %9, i64 %10
  %13 = getelementptr inbounds %0, %0 addrspace(1)* %0, i64 0, i32 3
  %14 = load atomic i64, i64 addrspace(1)* %13 syncscope("one-as") monotonic, align 8
  %15 = getelementptr %0, %0 addrspace(1)* %0, i64 0, i32 0
  %16 = load %1 addrspace(1)*, %1 addrspace(1)* addrspace(1)* %15, align 8, !tbaa !15
  %17 = and i64 %12, %8
  %18 = getelementptr inbounds %1, %1 addrspace(1)* %16, i64 %17, i32 0
  store i64 %14, i64 addrspace(1)* %18, align 8, !tbaa !27
  %19 = cmpxchg i64 addrspace(1)* %13, i64 %14, i64 %12 syncscope("one-as") release monotonic
  %20 = extractvalue { i64, i1 } %19, 1
  br i1 %20, label %26, label %21

21:                                               ; preds = %21, %6
  %22 = phi { i64, i1 } [ %24, %21 ], [ %19, %6 ]
  %23 = extractvalue { i64, i1 } %22, 0
  tail call void @llvm.amdgcn.s.sleep(i32 1) #13
  store i64 %23, i64 addrspace(1)* %18, align 8, !tbaa !27
  %24 = cmpxchg i64 addrspace(1)* %13, i64 %23, i64 %12 syncscope("one-as") release monotonic
  %25 = extractvalue { i64, i1 } %24, 1
  br i1 %25, label %26, label %21

26:                                               ; preds = %21, %6, %4
  ret void
}

; Function Attrs: argmemonly nofree nosync nounwind willreturn
declare void @llvm.lifetime.end.p5i8(i64 immarg, i8 addrspace(5)* nocapture) #7

; Function Attrs: nounwind willreturn
declare void @llvm.amdgcn.s.sleep(i32 immarg) #12

; Function Attrs: convergent norecurse nounwind
define internal void @__ockl_hsa_signal_add(i64 %0, i64 %1, i32 %2) local_unnamed_addr #8 {
  %4 = inttoptr i64 %0 to %4 addrspace(1)*
  %5 = getelementptr inbounds %4, %4 addrspace(1)* %4, i64 0, i32 1, i32 0
  switch i32 %2, label %6 [
    i32 1, label %8
    i32 2, label %8
    i32 3, label %10
    i32 4, label %12
    i32 5, label %14
  ]

6:                                                ; preds = %3
  %7 = atomicrmw add i64 addrspace(1)* %5, i64 %1 syncscope("one-as") monotonic
  br label %16

8:                                                ; preds = %3, %3
  %9 = atomicrmw add i64 addrspace(1)* %5, i64 %1 syncscope("one-as") acquire
  br label %16

10:                                               ; preds = %3
  %11 = atomicrmw add i64 addrspace(1)* %5, i64 %1 syncscope("one-as") release
  br label %16

12:                                               ; preds = %3
  %13 = atomicrmw add i64 addrspace(1)* %5, i64 %1 syncscope("one-as") acq_rel
  br label %16

14:                                               ; preds = %3
  %15 = atomicrmw add i64 addrspace(1)* %5, i64 %1 seq_cst
  br label %16

16:                                               ; preds = %14, %12, %10, %8, %6
  %17 = getelementptr inbounds %4, %4 addrspace(1)* %4, i64 0, i32 2
  %18 = load i64, i64 addrspace(1)* %17, align 16, !tbaa !28
  %19 = icmp eq i64 %18, 0
  br i1 %19, label %27, label %20

20:                                               ; preds = %16
  %21 = inttoptr i64 %18 to i64 addrspace(1)*
  %22 = getelementptr inbounds %4, %4 addrspace(1)* %4, i64 0, i32 3
  %23 = load i32, i32 addrspace(1)* %22, align 8, !tbaa !30
  %24 = zext i32 %23 to i64
  store atomic i64 %24, i64 addrspace(1)* %21 syncscope("one-as") release, align 8
  %25 = tail call i32 @llvm.amdgcn.readfirstlane(i32 %23) #13
  %26 = and i32 %25, 255
  tail call void @llvm.amdgcn.s.sendmsg(i32 1, i32 %26) #13
  br label %27

27:                                               ; preds = %20, %16
  ret void
}

; Function Attrs: nounwind
declare void @llvm.amdgcn.s.sendmsg(i32 immarg, i32) #13

; Function Attrs: nounwind readonly
declare i64 @llvm.read_register.i64(metadata) #14

; Function Attrs: nounwind readnone willreturn
declare i32 @llvm.amdgcn.mbcnt.lo(i32, i32) #15

; Function Attrs: nounwind readnone willreturn
declare i32 @llvm.amdgcn.mbcnt.hi(i32, i32) #15

; Function Attrs: convergent norecurse nounwind
define internal i64 @__ockl_printf_append_args(i64 %0, i32 %1, i64 %2, i64 %3, i64 %4, i64 %5, i64 %6, i64 %7, i64 %8, i32 %9) #4 {
  %11 = icmp eq i32 %9, 0
  %12 = or i64 %0, 2
  %13 = select i1 %11, i64 %0, i64 %12
  %14 = and i64 %13, -225
  %15 = zext i32 %1 to i64
  %16 = shl nuw nsw i64 %15, 5
  %17 = or i64 %14, %16
  %18 = tail call <2 x i64> @__ockl_hostcall_preview(i32 2, i64 %17, i64 %2, i64 %3, i64 %4, i64 %5, i64 %6, i64 %7, i64 %8) #17
  %19 = extractelement <2 x i64> %18, i64 0
  ret i64 %19
}

; Function Attrs: convergent norecurse nounwind
define internal i64 @__ockl_printf_append_string_n(i64 %0, i8* readonly %1, i64 %2, i32 %3) #4 {
  %5 = icmp eq i32 %3, 0
  %6 = or i64 %0, 2
  %7 = select i1 %5, i64 %0, i64 %6
  %8 = icmp eq i8* %1, null
  br i1 %8, label %9, label %13

9:                                                ; preds = %4
  %10 = and i64 %7, -225
  %11 = or i64 %10, 32
  %12 = tail call <2 x i64> @__ockl_hostcall_preview(i32 2, i64 %11, i64 0, i64 0, i64 0, i64 0, i64 0, i64 0, i64 0) #17
  br label %456

13:                                               ; preds = %4
  %14 = and i64 %7, 2
  %15 = and i64 %7, -3
  %16 = insertelement <2 x i64> zeroinitializer, i64 %15, i64 0
  br label %17

17:                                               ; preds = %450, %13
  %18 = phi i64 [ %2, %13 ], [ %453, %450 ]
  %19 = phi i8* [ %1, %13 ], [ %454, %450 ]
  %20 = phi <2 x i64> [ %16, %13 ], [ %452, %450 ]
  %21 = icmp ugt i64 %18, 56
  %22 = extractelement <2 x i64> %20, i64 0
  %23 = or i64 %22, %14
  %24 = insertelement <2 x i64> zeroinitializer, i64 %23, i64 0
  %25 = select i1 %21, <2 x i64> %20, <2 x i64> %24
  %26 = icmp ult i64 %18, 56
  %27 = select i1 %26, i64 %18, i64 56
  %28 = trunc i64 %27 to i32
  %29 = extractelement <2 x i64> %25, i64 0
  %30 = and i64 %29, -225
  %31 = shl nuw nsw i64 %27, 2
  %32 = add nuw nsw i64 %31, 28
  %33 = and i64 %32, 480
  %34 = or i64 %30, %33
  %35 = icmp ugt i32 %28, 7
  br i1 %35, label %38, label %36

36:                                               ; preds = %17
  %37 = icmp eq i32 %28, 0
  br i1 %37, label %92, label %78

38:                                               ; preds = %17
  %39 = load i8, i8* %19, align 1, !tbaa !20
  %40 = zext i8 %39 to i64
  %41 = getelementptr inbounds i8, i8* %19, i64 1
  %42 = load i8, i8* %41, align 1, !tbaa !20
  %43 = zext i8 %42 to i64
  %44 = shl nuw nsw i64 %43, 8
  %45 = or i64 %44, %40
  %46 = getelementptr inbounds i8, i8* %19, i64 2
  %47 = load i8, i8* %46, align 1, !tbaa !20
  %48 = zext i8 %47 to i64
  %49 = shl nuw nsw i64 %48, 16
  %50 = or i64 %45, %49
  %51 = getelementptr inbounds i8, i8* %19, i64 3
  %52 = load i8, i8* %51, align 1, !tbaa !20
  %53 = zext i8 %52 to i64
  %54 = shl nuw nsw i64 %53, 24
  %55 = or i64 %50, %54
  %56 = getelementptr inbounds i8, i8* %19, i64 4
  %57 = load i8, i8* %56, align 1, !tbaa !20
  %58 = zext i8 %57 to i64
  %59 = shl nuw nsw i64 %58, 32
  %60 = or i64 %55, %59
  %61 = getelementptr inbounds i8, i8* %19, i64 5
  %62 = load i8, i8* %61, align 1, !tbaa !20
  %63 = zext i8 %62 to i64
  %64 = shl nuw nsw i64 %63, 40
  %65 = or i64 %60, %64
  %66 = getelementptr inbounds i8, i8* %19, i64 6
  %67 = load i8, i8* %66, align 1, !tbaa !20
  %68 = zext i8 %67 to i64
  %69 = shl nuw nsw i64 %68, 48
  %70 = or i64 %65, %69
  %71 = getelementptr inbounds i8, i8* %19, i64 7
  %72 = load i8, i8* %71, align 1, !tbaa !20
  %73 = zext i8 %72 to i64
  %74 = shl nuw i64 %73, 56
  %75 = or i64 %70, %74
  %76 = add nsw i32 %28, -8
  %77 = getelementptr inbounds i8, i8* %19, i64 8
  br label %92

78:                                               ; preds = %78, %36
  %79 = phi i32 [ %90, %78 ], [ 0, %36 ]
  %80 = phi i64 [ %89, %78 ], [ 0, %36 ]
  %81 = zext i32 %79 to i64
  %82 = getelementptr inbounds i8, i8* %19, i64 %81
  %83 = load i8, i8* %82, align 1, !tbaa !20
  %84 = zext i8 %83 to i64
  %85 = shl i32 %79, 3
  %86 = and i32 %85, 56
  %87 = zext i32 %86 to i64
  %88 = shl nuw i64 %84, %87
  %89 = or i64 %88, %80
  %90 = add nuw nsw i32 %79, 1
  %91 = icmp eq i32 %90, %28
  br i1 %91, label %92, label %78

92:                                               ; preds = %78, %38, %36
  %93 = phi i8* [ %77, %38 ], [ %19, %36 ], [ %19, %78 ]
  %94 = phi i32 [ %76, %38 ], [ 0, %36 ], [ 0, %78 ]
  %95 = phi i64 [ %75, %38 ], [ 0, %36 ], [ %89, %78 ]
  %96 = icmp ugt i32 %94, 7
  br i1 %96, label %99, label %97

97:                                               ; preds = %92
  %98 = icmp eq i32 %94, 0
  br i1 %98, label %152, label %139

99:                                               ; preds = %92
  %100 = load i8, i8* %93, align 1, !tbaa !20
  %101 = zext i8 %100 to i64
  %102 = getelementptr inbounds i8, i8* %93, i64 1
  %103 = load i8, i8* %102, align 1, !tbaa !20
  %104 = zext i8 %103 to i64
  %105 = shl nuw nsw i64 %104, 8
  %106 = or i64 %105, %101
  %107 = getelementptr inbounds i8, i8* %93, i64 2
  %108 = load i8, i8* %107, align 1, !tbaa !20
  %109 = zext i8 %108 to i64
  %110 = shl nuw nsw i64 %109, 16
  %111 = or i64 %106, %110
  %112 = getelementptr inbounds i8, i8* %93, i64 3
  %113 = load i8, i8* %112, align 1, !tbaa !20
  %114 = zext i8 %113 to i64
  %115 = shl nuw nsw i64 %114, 24
  %116 = or i64 %111, %115
  %117 = getelementptr inbounds i8, i8* %93, i64 4
  %118 = load i8, i8* %117, align 1, !tbaa !20
  %119 = zext i8 %118 to i64
  %120 = shl nuw nsw i64 %119, 32
  %121 = or i64 %116, %120
  %122 = getelementptr inbounds i8, i8* %93, i64 5
  %123 = load i8, i8* %122, align 1, !tbaa !20
  %124 = zext i8 %123 to i64
  %125 = shl nuw nsw i64 %124, 40
  %126 = or i64 %121, %125
  %127 = getelementptr inbounds i8, i8* %93, i64 6
  %128 = load i8, i8* %127, align 1, !tbaa !20
  %129 = zext i8 %128 to i64
  %130 = shl nuw nsw i64 %129, 48
  %131 = or i64 %126, %130
  %132 = getelementptr inbounds i8, i8* %93, i64 7
  %133 = load i8, i8* %132, align 1, !tbaa !20
  %134 = zext i8 %133 to i64
  %135 = shl nuw i64 %134, 56
  %136 = or i64 %131, %135
  %137 = add nsw i32 %94, -8
  %138 = getelementptr inbounds i8, i8* %93, i64 8
  br label %152

139:                                              ; preds = %139, %97
  %140 = phi i32 [ %150, %139 ], [ 0, %97 ]
  %141 = phi i64 [ %149, %139 ], [ 0, %97 ]
  %142 = zext i32 %140 to i64
  %143 = getelementptr inbounds i8, i8* %93, i64 %142
  %144 = load i8, i8* %143, align 1, !tbaa !20
  %145 = zext i8 %144 to i64
  %146 = shl i32 %140, 3
  %147 = zext i32 %146 to i64
  %148 = shl nuw i64 %145, %147
  %149 = or i64 %148, %141
  %150 = add nuw nsw i32 %140, 1
  %151 = icmp eq i32 %150, %94
  br i1 %151, label %152, label %139

152:                                              ; preds = %139, %99, %97
  %153 = phi i8* [ %138, %99 ], [ %93, %97 ], [ %93, %139 ]
  %154 = phi i32 [ %137, %99 ], [ 0, %97 ], [ 0, %139 ]
  %155 = phi i64 [ %136, %99 ], [ 0, %97 ], [ %149, %139 ]
  %156 = icmp ugt i32 %154, 7
  br i1 %156, label %159, label %157

157:                                              ; preds = %152
  %158 = icmp eq i32 %154, 0
  br i1 %158, label %212, label %199

159:                                              ; preds = %152
  %160 = load i8, i8* %153, align 1, !tbaa !20
  %161 = zext i8 %160 to i64
  %162 = getelementptr inbounds i8, i8* %153, i64 1
  %163 = load i8, i8* %162, align 1, !tbaa !20
  %164 = zext i8 %163 to i64
  %165 = shl nuw nsw i64 %164, 8
  %166 = or i64 %165, %161
  %167 = getelementptr inbounds i8, i8* %153, i64 2
  %168 = load i8, i8* %167, align 1, !tbaa !20
  %169 = zext i8 %168 to i64
  %170 = shl nuw nsw i64 %169, 16
  %171 = or i64 %166, %170
  %172 = getelementptr inbounds i8, i8* %153, i64 3
  %173 = load i8, i8* %172, align 1, !tbaa !20
  %174 = zext i8 %173 to i64
  %175 = shl nuw nsw i64 %174, 24
  %176 = or i64 %171, %175
  %177 = getelementptr inbounds i8, i8* %153, i64 4
  %178 = load i8, i8* %177, align 1, !tbaa !20
  %179 = zext i8 %178 to i64
  %180 = shl nuw nsw i64 %179, 32
  %181 = or i64 %176, %180
  %182 = getelementptr inbounds i8, i8* %153, i64 5
  %183 = load i8, i8* %182, align 1, !tbaa !20
  %184 = zext i8 %183 to i64
  %185 = shl nuw nsw i64 %184, 40
  %186 = or i64 %181, %185
  %187 = getelementptr inbounds i8, i8* %153, i64 6
  %188 = load i8, i8* %187, align 1, !tbaa !20
  %189 = zext i8 %188 to i64
  %190 = shl nuw nsw i64 %189, 48
  %191 = or i64 %186, %190
  %192 = getelementptr inbounds i8, i8* %153, i64 7
  %193 = load i8, i8* %192, align 1, !tbaa !20
  %194 = zext i8 %193 to i64
  %195 = shl nuw i64 %194, 56
  %196 = or i64 %191, %195
  %197 = add nsw i32 %154, -8
  %198 = getelementptr inbounds i8, i8* %153, i64 8
  br label %212

199:                                              ; preds = %199, %157
  %200 = phi i32 [ %210, %199 ], [ 0, %157 ]
  %201 = phi i64 [ %209, %199 ], [ 0, %157 ]
  %202 = zext i32 %200 to i64
  %203 = getelementptr inbounds i8, i8* %153, i64 %202
  %204 = load i8, i8* %203, align 1, !tbaa !20
  %205 = zext i8 %204 to i64
  %206 = shl i32 %200, 3
  %207 = zext i32 %206 to i64
  %208 = shl nuw i64 %205, %207
  %209 = or i64 %208, %201
  %210 = add nuw nsw i32 %200, 1
  %211 = icmp eq i32 %210, %154
  br i1 %211, label %212, label %199

212:                                              ; preds = %199, %159, %157
  %213 = phi i8* [ %198, %159 ], [ %153, %157 ], [ %153, %199 ]
  %214 = phi i32 [ %197, %159 ], [ 0, %157 ], [ 0, %199 ]
  %215 = phi i64 [ %196, %159 ], [ 0, %157 ], [ %209, %199 ]
  %216 = icmp ugt i32 %214, 7
  br i1 %216, label %219, label %217

217:                                              ; preds = %212
  %218 = icmp eq i32 %214, 0
  br i1 %218, label %272, label %259

219:                                              ; preds = %212
  %220 = load i8, i8* %213, align 1, !tbaa !20
  %221 = zext i8 %220 to i64
  %222 = getelementptr inbounds i8, i8* %213, i64 1
  %223 = load i8, i8* %222, align 1, !tbaa !20
  %224 = zext i8 %223 to i64
  %225 = shl nuw nsw i64 %224, 8
  %226 = or i64 %225, %221
  %227 = getelementptr inbounds i8, i8* %213, i64 2
  %228 = load i8, i8* %227, align 1, !tbaa !20
  %229 = zext i8 %228 to i64
  %230 = shl nuw nsw i64 %229, 16
  %231 = or i64 %226, %230
  %232 = getelementptr inbounds i8, i8* %213, i64 3
  %233 = load i8, i8* %232, align 1, !tbaa !20
  %234 = zext i8 %233 to i64
  %235 = shl nuw nsw i64 %234, 24
  %236 = or i64 %231, %235
  %237 = getelementptr inbounds i8, i8* %213, i64 4
  %238 = load i8, i8* %237, align 1, !tbaa !20
  %239 = zext i8 %238 to i64
  %240 = shl nuw nsw i64 %239, 32
  %241 = or i64 %236, %240
  %242 = getelementptr inbounds i8, i8* %213, i64 5
  %243 = load i8, i8* %242, align 1, !tbaa !20
  %244 = zext i8 %243 to i64
  %245 = shl nuw nsw i64 %244, 40
  %246 = or i64 %241, %245
  %247 = getelementptr inbounds i8, i8* %213, i64 6
  %248 = load i8, i8* %247, align 1, !tbaa !20
  %249 = zext i8 %248 to i64
  %250 = shl nuw nsw i64 %249, 48
  %251 = or i64 %246, %250
  %252 = getelementptr inbounds i8, i8* %213, i64 7
  %253 = load i8, i8* %252, align 1, !tbaa !20
  %254 = zext i8 %253 to i64
  %255 = shl nuw i64 %254, 56
  %256 = or i64 %251, %255
  %257 = add i32 %214, -8
  %258 = getelementptr inbounds i8, i8* %213, i64 8
  br label %272

259:                                              ; preds = %259, %217
  %260 = phi i32 [ %270, %259 ], [ 0, %217 ]
  %261 = phi i64 [ %269, %259 ], [ 0, %217 ]
  %262 = zext i32 %260 to i64
  %263 = getelementptr inbounds i8, i8* %213, i64 %262
  %264 = load i8, i8* %263, align 1, !tbaa !20
  %265 = zext i8 %264 to i64
  %266 = shl i32 %260, 3
  %267 = zext i32 %266 to i64
  %268 = shl nuw i64 %265, %267
  %269 = or i64 %268, %261
  %270 = add nuw nsw i32 %260, 1
  %271 = icmp eq i32 %270, %214
  br i1 %271, label %272, label %259

272:                                              ; preds = %259, %219, %217
  %273 = phi i8* [ %258, %219 ], [ %213, %217 ], [ %213, %259 ]
  %274 = phi i32 [ %257, %219 ], [ 0, %217 ], [ 0, %259 ]
  %275 = phi i64 [ %256, %219 ], [ 0, %217 ], [ %269, %259 ]
  %276 = icmp ugt i32 %274, 7
  br i1 %276, label %279, label %277

277:                                              ; preds = %272
  %278 = icmp eq i32 %274, 0
  br i1 %278, label %332, label %319

279:                                              ; preds = %272
  %280 = load i8, i8* %273, align 1, !tbaa !20
  %281 = zext i8 %280 to i64
  %282 = getelementptr inbounds i8, i8* %273, i64 1
  %283 = load i8, i8* %282, align 1, !tbaa !20
  %284 = zext i8 %283 to i64
  %285 = shl nuw nsw i64 %284, 8
  %286 = or i64 %285, %281
  %287 = getelementptr inbounds i8, i8* %273, i64 2
  %288 = load i8, i8* %287, align 1, !tbaa !20
  %289 = zext i8 %288 to i64
  %290 = shl nuw nsw i64 %289, 16
  %291 = or i64 %286, %290
  %292 = getelementptr inbounds i8, i8* %273, i64 3
  %293 = load i8, i8* %292, align 1, !tbaa !20
  %294 = zext i8 %293 to i64
  %295 = shl nuw nsw i64 %294, 24
  %296 = or i64 %291, %295
  %297 = getelementptr inbounds i8, i8* %273, i64 4
  %298 = load i8, i8* %297, align 1, !tbaa !20
  %299 = zext i8 %298 to i64
  %300 = shl nuw nsw i64 %299, 32
  %301 = or i64 %296, %300
  %302 = getelementptr inbounds i8, i8* %273, i64 5
  %303 = load i8, i8* %302, align 1, !tbaa !20
  %304 = zext i8 %303 to i64
  %305 = shl nuw nsw i64 %304, 40
  %306 = or i64 %301, %305
  %307 = getelementptr inbounds i8, i8* %273, i64 6
  %308 = load i8, i8* %307, align 1, !tbaa !20
  %309 = zext i8 %308 to i64
  %310 = shl nuw nsw i64 %309, 48
  %311 = or i64 %306, %310
  %312 = getelementptr inbounds i8, i8* %273, i64 7
  %313 = load i8, i8* %312, align 1, !tbaa !20
  %314 = zext i8 %313 to i64
  %315 = shl nuw i64 %314, 56
  %316 = or i64 %311, %315
  %317 = add i32 %274, -8
  %318 = getelementptr inbounds i8, i8* %273, i64 8
  br label %332

319:                                              ; preds = %319, %277
  %320 = phi i32 [ %330, %319 ], [ 0, %277 ]
  %321 = phi i64 [ %329, %319 ], [ 0, %277 ]
  %322 = zext i32 %320 to i64
  %323 = getelementptr inbounds i8, i8* %273, i64 %322
  %324 = load i8, i8* %323, align 1, !tbaa !20
  %325 = zext i8 %324 to i64
  %326 = shl i32 %320, 3
  %327 = zext i32 %326 to i64
  %328 = shl nuw i64 %325, %327
  %329 = or i64 %328, %321
  %330 = add nuw nsw i32 %320, 1
  %331 = icmp eq i32 %330, %274
  br i1 %331, label %332, label %319

332:                                              ; preds = %319, %279, %277
  %333 = phi i8* [ %318, %279 ], [ %273, %277 ], [ %273, %319 ]
  %334 = phi i32 [ %317, %279 ], [ 0, %277 ], [ 0, %319 ]
  %335 = phi i64 [ %316, %279 ], [ 0, %277 ], [ %329, %319 ]
  %336 = icmp ugt i32 %334, 7
  br i1 %336, label %339, label %337

337:                                              ; preds = %332
  %338 = icmp eq i32 %334, 0
  br i1 %338, label %392, label %379

339:                                              ; preds = %332
  %340 = load i8, i8* %333, align 1, !tbaa !20
  %341 = zext i8 %340 to i64
  %342 = getelementptr inbounds i8, i8* %333, i64 1
  %343 = load i8, i8* %342, align 1, !tbaa !20
  %344 = zext i8 %343 to i64
  %345 = shl nuw nsw i64 %344, 8
  %346 = or i64 %345, %341
  %347 = getelementptr inbounds i8, i8* %333, i64 2
  %348 = load i8, i8* %347, align 1, !tbaa !20
  %349 = zext i8 %348 to i64
  %350 = shl nuw nsw i64 %349, 16
  %351 = or i64 %346, %350
  %352 = getelementptr inbounds i8, i8* %333, i64 3
  %353 = load i8, i8* %352, align 1, !tbaa !20
  %354 = zext i8 %353 to i64
  %355 = shl nuw nsw i64 %354, 24
  %356 = or i64 %351, %355
  %357 = getelementptr inbounds i8, i8* %333, i64 4
  %358 = load i8, i8* %357, align 1, !tbaa !20
  %359 = zext i8 %358 to i64
  %360 = shl nuw nsw i64 %359, 32
  %361 = or i64 %356, %360
  %362 = getelementptr inbounds i8, i8* %333, i64 5
  %363 = load i8, i8* %362, align 1, !tbaa !20
  %364 = zext i8 %363 to i64
  %365 = shl nuw nsw i64 %364, 40
  %366 = or i64 %361, %365
  %367 = getelementptr inbounds i8, i8* %333, i64 6
  %368 = load i8, i8* %367, align 1, !tbaa !20
  %369 = zext i8 %368 to i64
  %370 = shl nuw nsw i64 %369, 48
  %371 = or i64 %366, %370
  %372 = getelementptr inbounds i8, i8* %333, i64 7
  %373 = load i8, i8* %372, align 1, !tbaa !20
  %374 = zext i8 %373 to i64
  %375 = shl nuw i64 %374, 56
  %376 = or i64 %371, %375
  %377 = add i32 %334, -8
  %378 = getelementptr inbounds i8, i8* %333, i64 8
  br label %392

379:                                              ; preds = %379, %337
  %380 = phi i32 [ %390, %379 ], [ 0, %337 ]
  %381 = phi i64 [ %389, %379 ], [ 0, %337 ]
  %382 = zext i32 %380 to i64
  %383 = getelementptr inbounds i8, i8* %333, i64 %382
  %384 = load i8, i8* %383, align 1, !tbaa !20
  %385 = zext i8 %384 to i64
  %386 = shl i32 %380, 3
  %387 = zext i32 %386 to i64
  %388 = shl nuw i64 %385, %387
  %389 = or i64 %388, %381
  %390 = add nuw nsw i32 %380, 1
  %391 = icmp eq i32 %390, %334
  br i1 %391, label %392, label %379

392:                                              ; preds = %379, %339, %337
  %393 = phi i8* [ %378, %339 ], [ %333, %337 ], [ %333, %379 ]
  %394 = phi i32 [ %377, %339 ], [ 0, %337 ], [ 0, %379 ]
  %395 = phi i64 [ %376, %339 ], [ 0, %337 ], [ %389, %379 ]
  %396 = icmp ugt i32 %394, 7
  br i1 %396, label %399, label %397

397:                                              ; preds = %392
  %398 = icmp eq i32 %394, 0
  br i1 %398, label %450, label %437

399:                                              ; preds = %392
  %400 = load i8, i8* %393, align 1, !tbaa !20
  %401 = zext i8 %400 to i64
  %402 = getelementptr inbounds i8, i8* %393, i64 1
  %403 = load i8, i8* %402, align 1, !tbaa !20
  %404 = zext i8 %403 to i64
  %405 = shl nuw nsw i64 %404, 8
  %406 = or i64 %405, %401
  %407 = getelementptr inbounds i8, i8* %393, i64 2
  %408 = load i8, i8* %407, align 1, !tbaa !20
  %409 = zext i8 %408 to i64
  %410 = shl nuw nsw i64 %409, 16
  %411 = or i64 %406, %410
  %412 = getelementptr inbounds i8, i8* %393, i64 3
  %413 = load i8, i8* %412, align 1, !tbaa !20
  %414 = zext i8 %413 to i64
  %415 = shl nuw nsw i64 %414, 24
  %416 = or i64 %411, %415
  %417 = getelementptr inbounds i8, i8* %393, i64 4
  %418 = load i8, i8* %417, align 1, !tbaa !20
  %419 = zext i8 %418 to i64
  %420 = shl nuw nsw i64 %419, 32
  %421 = or i64 %416, %420
  %422 = getelementptr inbounds i8, i8* %393, i64 5
  %423 = load i8, i8* %422, align 1, !tbaa !20
  %424 = zext i8 %423 to i64
  %425 = shl nuw nsw i64 %424, 40
  %426 = or i64 %421, %425
  %427 = getelementptr inbounds i8, i8* %393, i64 6
  %428 = load i8, i8* %427, align 1, !tbaa !20
  %429 = zext i8 %428 to i64
  %430 = shl nuw nsw i64 %429, 48
  %431 = or i64 %426, %430
  %432 = getelementptr inbounds i8, i8* %393, i64 7
  %433 = load i8, i8* %432, align 1, !tbaa !20
  %434 = zext i8 %433 to i64
  %435 = shl nuw i64 %434, 56
  %436 = or i64 %431, %435
  br label %450

437:                                              ; preds = %437, %397
  %438 = phi i32 [ %448, %437 ], [ 0, %397 ]
  %439 = phi i64 [ %447, %437 ], [ 0, %397 ]
  %440 = zext i32 %438 to i64
  %441 = getelementptr inbounds i8, i8* %393, i64 %440
  %442 = load i8, i8* %441, align 1, !tbaa !20
  %443 = zext i8 %442 to i64
  %444 = shl i32 %438, 3
  %445 = zext i32 %444 to i64
  %446 = shl nuw i64 %443, %445
  %447 = or i64 %446, %439
  %448 = add nuw nsw i32 %438, 1
  %449 = icmp eq i32 %448, %394
  br i1 %449, label %450, label %437

450:                                              ; preds = %437, %399, %397
  %451 = phi i64 [ %436, %399 ], [ 0, %397 ], [ %447, %437 ]
  %452 = tail call <2 x i64> @__ockl_hostcall_preview(i32 2, i64 %34, i64 %95, i64 %155, i64 %215, i64 %275, i64 %335, i64 %395, i64 %451) #17
  %453 = sub i64 %18, %27
  %454 = getelementptr inbounds i8, i8* %19, i64 %27
  %455 = icmp eq i64 %453, 0
  br i1 %455, label %456, label %17

456:                                              ; preds = %450, %9
  %457 = phi <2 x i64> [ %12, %9 ], [ %452, %450 ]
  %458 = extractelement <2 x i64> %457, i64 0
  ret i64 %458
}

; Function Attrs: convergent norecurse nounwind readnone
define internal i64 @__ockl_get_local_id(i32 %0) #16 {
  switch i32 %0, label %8 [
    i32 0, label %2
    i32 1, label %4
    i32 2, label %6
  ]

2:                                                ; preds = %1
  %3 = tail call i32 @llvm.amdgcn.workitem.id.x(), !range !31
  br label %8

4:                                                ; preds = %1
  %5 = tail call i32 @llvm.amdgcn.workitem.id.y(), !range !31
  br label %8

6:                                                ; preds = %1
  %7 = tail call i32 @llvm.amdgcn.workitem.id.z(), !range !31
  br label %8

8:                                                ; preds = %6, %4, %2, %1
  %9 = phi i32 [ %7, %6 ], [ %5, %4 ], [ %3, %2 ], [ 0, %1 ]
  %10 = zext i32 %9 to i64
  ret i64 %10
}

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.x() #5

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.y() #5

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workitem.id.z() #5

; Function Attrs: convergent norecurse nounwind readnone
define internal i64 @__ockl_get_group_id(i32 %0) #16 {
  switch i32 %0, label %8 [
    i32 0, label %2
    i32 1, label %4
    i32 2, label %6
  ]

2:                                                ; preds = %1
  %3 = tail call i32 @llvm.amdgcn.workgroup.id.x()
  br label %8

4:                                                ; preds = %1
  %5 = tail call i32 @llvm.amdgcn.workgroup.id.y()
  br label %8

6:                                                ; preds = %1
  %7 = tail call i32 @llvm.amdgcn.workgroup.id.z()
  br label %8

8:                                                ; preds = %6, %4, %2, %1
  %9 = phi i32 [ %7, %6 ], [ %5, %4 ], [ %3, %2 ], [ 0, %1 ]
  %10 = zext i32 %9 to i64
  ret i64 %10
}

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.x() #5

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.y() #5

; Function Attrs: nounwind readnone speculatable willreturn
declare i32 @llvm.amdgcn.workgroup.id.z() #5

attributes #0 = { convergent noinline nounwind "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #1 = { cold noreturn nounwind }
attributes #2 = { convergent noinline nounwind "amdgpu-flat-work-group-size"="1,1024" "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+add-no-carry-insts,+aperture-regs,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+ds-src2-insts,+enable-ds128,+enable-prt-strict-null,+fast-denormal-f32,+fast-fmaf,+flat-address-space,+flat-for-global,+flat-global-insts,+flat-inst-offsets,+flat-scratch-insts,+fma-mix-insts,+fp64,+gcn3-encoding,+gfx7-gfx8-gfx9-insts,+gfx8-insts,+gfx9,+gfx9-insts,+half-rate-64-ops,+image-gather4-d16-bug,+int-clamp-insts,+inv-2pi-inline-imm,+ldsbankcount32,+load-store-opt,+localmemorysize65536,+mad-mac-f32-insts,+promote-alloca,+r128-a16,+s-memrealtime,+s-memtime-inst,+scalar-atomics,+scalar-flat-scratch-insts,+scalar-stores,+sdwa,+sdwa-omod,+sdwa-scalar,+sdwa-sdst,+sramecc-support,+trap-handler,+unaligned-access-mode,+unaligned-buffer-access,+unaligned-ds-access,+vgpr-index-mode,+vop3p,-wavefrontsize16,-wavefrontsize32,+wavefrontsize64,+xnack-support" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #3 = { convergent noinline norecurse nounwind "amdgpu-flat-work-group-size"="1,1024" "amdgpu-implicitarg-num-bytes"="56" "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="gfx906" "target-features"="+16-bit-insts,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+flat-address-space,+gfx8-insts,+gfx9-insts,+s-memrealtime" "uniform-work-group-size"="true" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #4 = { convergent norecurse nounwind "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="128" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #5 = { nounwind readnone speculatable willreturn }
attributes #6 = { convergent noinline norecurse nounwind optnone "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="128" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #7 = { argmemonly nofree nosync nounwind willreturn }
attributes #8 = { convergent norecurse nounwind "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #9 = { convergent nounwind readnone willreturn }
attributes #10 = { convergent norecurse nounwind readonly "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #11 = { convergent nofree norecurse nounwind "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #12 = { nounwind willreturn }
attributes #13 = { nounwind }
attributes #14 = { nounwind readonly }
attributes #15 = { nounwind readnone willreturn }
attributes #16 = { convergent norecurse nounwind readnone "amdgpu-flat-work-group-size"="1,1024" "amdgpu-unsafe-fp-atomics"="true" "disable-tail-calls"="false" "frame-pointer"="none" "less-precise-fpmad"="false" "min-legal-vector-width"="0" "no-infs-fp-math"="false" "no-jump-tables"="false" "no-nans-fp-math"="false" "no-signed-zeros-fp-math"="false" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-features"="+16-bit-insts,+add-no-carry-insts,+aperture-regs,+ci-insts,+dl-insts,+dot1-insts,+dot2-insts,+dpp,+ds-src2-insts,+enable-ds128,+enable-prt-strict-null,+fast-denormal-f32,+fast-fmaf,+flat-address-space,+flat-for-global,+flat-global-insts,+flat-inst-offsets,+flat-scratch-insts,+fma-mix-insts,+fp64,+gcn3-encoding,+gfx7-gfx8-gfx9-insts,+gfx8-insts,+gfx9,+gfx9-insts,+half-rate-64-ops,+image-gather4-d16-bug,+int-clamp-insts,+inv-2pi-inline-imm,+ldsbankcount32,+load-store-opt,+localmemorysize65536,+mad-mac-f32-insts,+promote-alloca,+r128-a16,+s-memrealtime,+s-memtime-inst,+scalar-atomics,+scalar-flat-scratch-insts,+scalar-stores,+sdwa,+sdwa-omod,+sdwa-scalar,+sdwa-sdst,+sramecc-support,+trap-handler,+unaligned-access-mode,+unaligned-buffer-access,+unaligned-ds-access,+vgpr-index-mode,+vop3p,-wavefrontsize16,-wavefrontsize32,+wavefrontsize64,+xnack-support" "unsafe-fp-math"="false" "use-soft-float"="false" }
attributes #17 = { convergent nounwind }
attributes #18 = { convergent nounwind readnone }
attributes #19 = { convergent }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2, !2}
!opencl.ocl.version = !{!3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3, !3}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"PIC Level", i32 1}
!2 = !{!"clang version 12.0.0 (https://github.com/RadeonOpenCompute/llvm-project roc-4.2.0 21161 b204d7f0cae65b6cd4446eec50fc1fb675d582af)"}
!3 = !{i32 2, i32 0}
!4 = distinct !{!4, !5}
!5 = !{!"llvm.loop.mustprogress"}
!6 = distinct !{!6, !5}
!7 = !{!8, !8, i64 0}
!8 = !{!"long", !9, i64 0}
!9 = !{!"omnipotent char", !10, i64 0}
!10 = !{!"Simple C/C++ TBAA"}
!11 = !{!12, !12, i64 0}
!12 = !{!"any pointer", !9, i64 0}
!13 = !{!14, !14, i64 0}
!14 = !{!"int", !9, i64 0}
!15 = !{!16, !12, i64 0}
!16 = !{!"", !12, i64 0, !12, i64 8, !17, i64 16, !8, i64 24, !8, i64 32, !8, i64 40}
!17 = !{!"hsa_signal_s", !8, i64 0}
!18 = !{!16, !8, i64 40}
!19 = !{!16, !12, i64 8}
!20 = !{!9, !9, i64 0}
!21 = !{i32 2509}
!22 = !{!"exec"}
!23 = !{!24, !14, i64 16}
!24 = !{!"", !8, i64 0, !8, i64 8, !14, i64 16, !14, i64 20}
!25 = !{!24, !8, i64 8}
!26 = !{!24, !14, i64 20}
!27 = !{!24, !8, i64 0}
!28 = !{!29, !8, i64 16}
!29 = !{!"amd_signal_s", !8, i64 0, !9, i64 8, !8, i64 16, !14, i64 24, !14, i64 28, !8, i64 32, !8, i64 40, !9, i64 48, !9, i64 56}
!30 = !{!29, !14, i64 24}
!31 = !{i32 0, i32 1024}
