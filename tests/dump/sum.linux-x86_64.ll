source_filename = "sum"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define internal noundef i64 @sum.sum(i64 %p0.0, i64 %p0.1) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca i64, align 8
  %t2 = alloca i64, align 8
  %t3 = alloca ptr, align 8
  %t4 = alloca i64, align 8
  %t5 = alloca i8, align 1
  %t6 = alloca ptr, align 8
  %t7 = alloca i64, align 8
  %t8 = alloca ptr, align 8
  %t9 = alloca i32, align 4
  %t10 = alloca i64, align 8
  %a0 = alloca [16 x i8], align 8
  store i64 %p0.0, ptr %a0, align 8
  %v0 = getelementptr i8, ptr %a0, i64 8
  store i64 %p0.1, ptr %v0, align 8
  store ptr %a0, ptr %t0, align 8
  store i64 0, ptr %t1, align 8
  store i64 0, ptr %t2, align 8
  br label %b1

b1:
  %v1 = load ptr, ptr %t0, align 8
  %v2 = getelementptr inbounds i8, ptr %v1, i64 8
  store ptr %v2, ptr %t3, align 8
  %v3 = load ptr, ptr %t3, align 8
  %v4 = load i64, ptr %v3, align 8, !tbaa !15
  store i64 %v4, ptr %t4, align 8
  %v5 = load i64, ptr %t2, align 8
  %v6 = load i64, ptr %t4, align 8
  %v7 = icmp slt i64 %v5, %v6
  %v8 = zext i1 %v7 to i8
  store i8 %v8, ptr %t5, align 1
  %v9 = load i8, ptr %t5, align 1
  %v10 = trunc i8 %v9 to i1
  br i1 %v10, label %b2, label %b3

b2:
  %v11 = load ptr, ptr %t0, align 8
  %v12 = load ptr, ptr %v11, align 8
  store ptr %v12, ptr %t6, align 8
  %v13 = load i64, ptr %t2, align 8
  %v14 = and i64 2, 63
  %v15 = shl i64 %v13, %v14
  store i64 %v15, ptr %t7, align 8
  %v16 = load ptr, ptr %t6, align 8
  %v17 = load i64, ptr %t7, align 8
  %v18 = getelementptr i8, ptr %v16, i64 %v17
  store ptr %v18, ptr %t8, align 8
  %v19 = load ptr, ptr %t8, align 8
  %v20 = load i32, ptr %v19, align 4, !tbaa !14
  store i32 %v20, ptr %t9, align 4
  %v21 = load i32, ptr %t9, align 4
  %v22 = sext i32 %v21 to i64
  store i64 %v22, ptr %t10, align 8
  %v23 = load i64, ptr %t1, align 8
  %v24 = load i64, ptr %t10, align 8
  %v25 = add i64 %v23, %v24
  store i64 %v25, ptr %t1, align 8
  %v26 = load i64, ptr %t2, align 8
  %v27 = add i64 %v26, 1
  store i64 %v27, ptr %t2, align 8
  br label %b1

b3:
  %v28 = load i64, ptr %t1, align 8
  ret i64 %v28
}

define internal void @sum.fill(i64 %p0.0, i64 %p0.1) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca i64, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca i64, align 8
  %t4 = alloca i8, align 1
  %t5 = alloca ptr, align 8
  %t6 = alloca i64, align 8
  %t7 = alloca ptr, align 8
  %a0 = alloca [16 x i8], align 8
  store i64 %p0.0, ptr %a0, align 8
  %v0 = getelementptr i8, ptr %a0, i64 8
  store i64 %p0.1, ptr %v0, align 8
  store ptr %a0, ptr %t0, align 8
  store i64 0, ptr %t1, align 8
  br label %b1

b1:
  %v1 = load ptr, ptr %t0, align 8
  %v2 = getelementptr inbounds i8, ptr %v1, i64 8
  store ptr %v2, ptr %t2, align 8
  %v3 = load ptr, ptr %t2, align 8
  %v4 = load i64, ptr %v3, align 8, !tbaa !15
  store i64 %v4, ptr %t3, align 8
  %v5 = load i64, ptr %t1, align 8
  %v6 = load i64, ptr %t3, align 8
  %v7 = icmp slt i64 %v5, %v6
  %v8 = zext i1 %v7 to i8
  store i8 %v8, ptr %t4, align 1
  %v9 = load i8, ptr %t4, align 1
  %v10 = trunc i8 %v9 to i1
  br i1 %v10, label %b2, label %b3

b2:
  %v11 = load ptr, ptr %t0, align 8
  %v12 = load ptr, ptr %v11, align 8
  store ptr %v12, ptr %t5, align 8
  %v13 = load i64, ptr %t1, align 8
  %v14 = and i64 1, 63
  %v15 = shl i64 %v13, %v14
  store i64 %v15, ptr %t6, align 8
  %v16 = load ptr, ptr %t5, align 8
  %v17 = load i64, ptr %t6, align 8
  %v18 = getelementptr i8, ptr %v16, i64 %v17
  store ptr %v18, ptr %t7, align 8
  %v19 = load ptr, ptr %t7, align 8
  store i16 7, ptr %v19, align 2, !tbaa !13
  %v20 = load i64, ptr %t1, align 8
  %v21 = add i64 %v20, 1
  store i64 %v21, ptr %t1, align 8
  br label %b1

b3:
  ret void
}

attributes #0 = { nounwind "frame-pointer"="non-leaf" "target-cpu"="x86-64-v3" "target-features"="+avx,+avx2,+bmi,+bmi2,+cmov,+crc32,+cx16,+cx8,+f16c,+fma,+fxsr,+lzcnt,+mmx,+movbe,+popcnt,+sahf,+sse,+sse2,+sse3,+sse4.1,+sse4.2,+ssse3,+x87,+xsave" }
attributes #1 = { nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}
!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{!"antic VERSION"}
!5 = !{!"anti"}
!6 = !{!"byte", !5, i64 0}
!7 = !{!"i16", !6, i64 0}
!8 = !{!"i32", !6, i64 0}
!9 = !{!"i64", !6, i64 0}
!10 = !{!"f32", !6, i64 0}
!11 = !{!"f64", !6, i64 0}
!12 = !{!"ptr", !6, i64 0}
!13 = !{!7, !7, i64 0}
!14 = !{!8, !8, i64 0}
!15 = !{!9, !9, i64 0}
!16 = !{!10, !10, i64 0}
!17 = !{!11, !11, i64 0}
!18 = !{!12, !12, i64 0}
