source_filename = "sum"
target datalayout = "e-m:o-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-n32:64-S128-Fn32"
target triple = "arm64-apple-macos11.0"

define internal noundef i64 @sum.sum([2 x i64] %p0.0) #0 {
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
  store [2 x i64] %p0.0, ptr %a0, align 8
  store ptr %a0, ptr %t0, align 8
  store i64 0, ptr %t1, align 8
  store i64 0, ptr %t2, align 8
  br label %b1

b1:
  %v0 = load ptr, ptr %t0, align 8
  %v1 = getelementptr inbounds i8, ptr %v0, i64 8
  store ptr %v1, ptr %t3, align 8
  %v2 = load ptr, ptr %t3, align 8
  %v3 = load i64, ptr %v2, align 8, !tbaa !15
  store i64 %v3, ptr %t4, align 8
  %v4 = load i64, ptr %t2, align 8
  %v5 = load i64, ptr %t4, align 8
  %v6 = icmp slt i64 %v4, %v5
  %v7 = zext i1 %v6 to i8
  store i8 %v7, ptr %t5, align 1
  %v8 = load i8, ptr %t5, align 1
  %v9 = trunc i8 %v8 to i1
  br i1 %v9, label %b2, label %b3

b2:
  %v10 = load ptr, ptr %t0, align 8
  %v11 = load ptr, ptr %v10, align 8
  store ptr %v11, ptr %t6, align 8
  %v12 = load i64, ptr %t2, align 8
  %v13 = and i64 2, 63
  %v14 = shl i64 %v12, %v13
  store i64 %v14, ptr %t7, align 8
  %v15 = load ptr, ptr %t6, align 8
  %v16 = load i64, ptr %t7, align 8
  %v17 = getelementptr i8, ptr %v15, i64 %v16
  store ptr %v17, ptr %t8, align 8
  %v18 = load ptr, ptr %t8, align 8
  %v19 = load i32, ptr %v18, align 4, !tbaa !14
  store i32 %v19, ptr %t9, align 4
  %v20 = load i32, ptr %t9, align 4
  %v21 = sext i32 %v20 to i64
  store i64 %v21, ptr %t10, align 8
  %v22 = load i64, ptr %t1, align 8
  %v23 = load i64, ptr %t10, align 8
  %v24 = add i64 %v22, %v23
  store i64 %v24, ptr %t1, align 8
  %v25 = load i64, ptr %t2, align 8
  %v26 = add i64 %v25, 1
  store i64 %v26, ptr %t2, align 8
  br label %b1

b3:
  %v27 = load i64, ptr %t1, align 8
  ret i64 %v27
}

define internal void @sum.fill([2 x i64] %p0.0) #0 {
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
  store [2 x i64] %p0.0, ptr %a0, align 8
  store ptr %a0, ptr %t0, align 8
  store i64 0, ptr %t1, align 8
  br label %b1

b1:
  %v0 = load ptr, ptr %t0, align 8
  %v1 = getelementptr inbounds i8, ptr %v0, i64 8
  store ptr %v1, ptr %t2, align 8
  %v2 = load ptr, ptr %t2, align 8
  %v3 = load i64, ptr %v2, align 8, !tbaa !15
  store i64 %v3, ptr %t3, align 8
  %v4 = load i64, ptr %t1, align 8
  %v5 = load i64, ptr %t3, align 8
  %v6 = icmp slt i64 %v4, %v5
  %v7 = zext i1 %v6 to i8
  store i8 %v7, ptr %t4, align 1
  %v8 = load i8, ptr %t4, align 1
  %v9 = trunc i8 %v8 to i1
  br i1 %v9, label %b2, label %b3

b2:
  %v10 = load ptr, ptr %t0, align 8
  %v11 = load ptr, ptr %v10, align 8
  store ptr %v11, ptr %t5, align 8
  %v12 = load i64, ptr %t1, align 8
  %v13 = and i64 1, 63
  %v14 = shl i64 %v12, %v13
  store i64 %v14, ptr %t6, align 8
  %v15 = load ptr, ptr %t5, align 8
  %v16 = load i64, ptr %t6, align 8
  %v17 = getelementptr i8, ptr %v15, i64 %v16
  store ptr %v17, ptr %t7, align 8
  %v18 = load ptr, ptr %t7, align 8
  store i16 7, ptr %v18, align 2, !tbaa !13
  %v19 = load i64, ptr %t1, align 8
  %v20 = add i64 %v19, 1
  store i64 %v20, ptr %t1, align 8
  br label %b1

b3:
  ret void
}

attributes #0 = { nounwind "frame-pointer"="non-leaf" "target-cpu"="generic" "target-features"="+bti,+ccidx,+complxnum,+crc,+dit,+dotprod,+flagm,+fp-armv8,+fp16fml,+fullfp16,+jsconv,+lse,+neon,+pauth,+predres,+ras,+rcpc,+rdm,+sb,+ssbs,+v8.1a,+v8.2a,+v8.3a,+v8.4a,+v8.5a,+v8a,-fmv" "tune-cpu"="apple-m1" }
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
