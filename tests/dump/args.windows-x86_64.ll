source_filename = "args"
target datalayout = "e-m:w-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-windows-msvc"

define internal noundef i64 @_A4args_eight(i64 noundef %p0, i64 noundef %p1, i64 noundef %p2, i64 noundef %p3, i64 noundef %p4, i64 noundef %p5, i64 noundef %p6, i64 noundef %p7) #0 !dbg !13 {
b0:
  %t0 = alloca i64, align 8
  %t1 = alloca i64, align 8
  %t2 = alloca i64, align 8
  %t3 = alloca i64, align 8
  %t4 = alloca i64, align 8
  %t5 = alloca i64, align 8
  %t6 = alloca i64, align 8
  %t7 = alloca i64, align 8
  %t8 = alloca i64, align 8
  store i64 %p0, ptr %t0, align 8
  store i64 %p1, ptr %t1, align 8
  store i64 %p2, ptr %t2, align 8
  store i64 %p3, ptr %t3, align 8
  store i64 %p4, ptr %t4, align 8
  store i64 %p5, ptr %t5, align 8
  store i64 %p6, ptr %t6, align 8
  store i64 %p7, ptr %t7, align 8
  %v0 = load i64, ptr %t0, align 8, !dbg !14
  %v1 = load i64, ptr %t7, align 8
  %v2 = add i64 %v0, %v1
  store i64 %v2, ptr %t8, align 8
  %v3 = load i64, ptr %t8, align 8
  ret i64 %v3
}

define internal noundef i64 @_A4args_main() noinline #0 !dbg !15 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca ptr, align 8
  %t4 = alloca ptr, align 8
  %t5 = alloca i64, align 8
  %t6 = alloca i32, align 4
  %v0 = call ptr (i64, i64, i64, i64) @anti_rt_alloc_aligned(i64 4, i64 1, i64 16, i64 1), !dbg !16
  store ptr %v0, ptr %t0, align 8
  %v1 = load ptr, ptr %t0, align 8
  %v2 = getelementptr i8, ptr %v1, i64 0
  store ptr %v2, ptr %t1, align 8
  %v3 = load ptr, ptr %t1, align 8
  store i8 37, ptr %v3, align 1
  %v4 = load ptr, ptr %t0, align 8
  %v5 = getelementptr i8, ptr %v4, i64 1
  store ptr %v5, ptr %t2, align 8
  %v6 = load ptr, ptr %t2, align 8
  store i8 100, ptr %v6, align 1
  %v7 = load ptr, ptr %t0, align 8
  %v8 = getelementptr i8, ptr %v7, i64 2
  store ptr %v8, ptr %t3, align 8
  %v9 = load ptr, ptr %t3, align 8
  store i8 10, ptr %v9, align 1
  %v10 = load ptr, ptr %t0, align 8
  %v11 = getelementptr i8, ptr %v10, i64 3
  store ptr %v11, ptr %t4, align 8
  %v12 = load ptr, ptr %t4, align 8
  store i8 0, ptr %v12, align 1
  %v13 = call i64 (i64, i64, i64, i64, i64, i64, i64, i64) @_A4args_eight(i64 1, i64 2, i64 3, i64 4, i64 5, i64 6, i64 7, i64 8), !dbg !16
  store i64 %v13, ptr %t5, align 8
  %v14 = load ptr, ptr %t0, align 8
  %v15 = load i64, ptr %t5, align 8
  %v16 = call i32 (ptr, ...) @printf(ptr %v14, i64 %v15), !dbg !16
  store i32 %v16, ptr %t6, align 4
  ret i64 0
}

@_A4anti2rt_main = alias i64 (), ptr @_A4args_main

@llvm.compiler.used = appending global [1 x ptr] [ptr @_A4args_main], section "llvm.metadata"

declare noundef i32 @printf(ptr noundef, ...) #1
declare noalias noundef ptr @anti_rt_alloc_aligned(i64 noundef, i64 noundef, i64 noundef, i64 noundef) #1

attributes #0 = { nounwind uwtable(sync) "frame-pointer"="none" "stack-probe-size"="4096" "target-cpu"="x86-64-v3" "target-features"="+avx,+avx2,+bmi,+bmi2,+cmov,+crc32,+cx16,+cx8,+f16c,+fma,+fxsr,+lzcnt,+mmx,+movbe,+popcnt,+sahf,+sse,+sse2,+sse3,+sse4.1,+sse4.2,+ssse3,+x87,+xsave" }
attributes #1 = { nounwind }

!llvm.module.flags = !{!0, !1, !2, !6, !7}
!llvm.ident = !{!3}
!0 = !{i32 1, !"wchar_size", i32 2}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{i32 7, !"uwtable", i32 2}
!3 = !{!"antic VERSION"}
!llvm.dbg.cu = !{!8}
!6 = !{i32 2, !"Debug Info Version", i32 3}
!7 = !{i32 2, !"CodeView", i32 1}
!8 = distinct !DICompileUnit(language: DW_LANG_C11, file: !9, producer: "antic VERSION", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug)
!9 = !DIFile(filename: "args.anti", directory: "")
!11 = !DISubroutineType(types: !12)
!12 = !{null}
!13 = distinct !DISubprogram(name: "args.eight", scope: !9, file: !9, line: 0, type: !11, scopeLine: 0, spFlags: DISPFlagLocalToUnit | DISPFlagDefinition | DISPFlagOptimized, unit: !8)
!14 = !DILocation(line: 0, column: 0, scope: !13)
!15 = distinct !DISubprogram(name: "args.main", scope: !9, file: !9, line: 0, type: !11, scopeLine: 0, spFlags: DISPFlagLocalToUnit | DISPFlagDefinition | DISPFlagOptimized, unit: !8)
!16 = !DILocation(line: 0, column: 0, scope: !15)
