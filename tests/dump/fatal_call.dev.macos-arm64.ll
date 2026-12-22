source_filename = "fatal_call"
target datalayout = "e-m:o-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-n32:64-S128-Fn32"
target triple = "arm64-apple-macos11.0"

define hidden noundef ptr @fatal_call.checked(ptr noundef %p0, ptr noundef nonnull dereferenceable(8) %p1) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca i8, align 1
  %t4 = alloca ptr, align 8
  %t5 = alloca ptr, align 8
  %t6 = alloca ptr, align 8
  %t7 = alloca ptr, align 8
  %t8 = alloca ptr, align 8
  %t9 = alloca i64, align 8
  %t10 = alloca i8, align 1
  %t11 = alloca i64, align 8
  %t12 = alloca ptr, align 8
  %t13 = alloca i8, align 1
  %t14 = alloca ptr, align 8
  %t15 = alloca ptr, align 8
  %s2 = alloca [16 x i8], align 8
  %a0 = alloca [16 x i8], align 8
  store ptr %p0, ptr %t0, align 8
  store ptr %p1, ptr %t1, align 8
  store ptr %s2, ptr %t2, align 8
  %v0 = load ptr, ptr %t0, align 8
  %v1 = icmp eq ptr %v0, null
  %v2 = zext i1 %v1 to i8
  store i8 %v2, ptr %t3, align 1
  %v3 = load i8, ptr %t3, align 1
  %v4 = trunc i8 %v3 to i1
  br i1 %v4, label %b1, label %b2

b1:
  store ptr @fatal_call.0, ptr %t4, align 8
  %v5 = load ptr, ptr %t4, align 8
  %v6 = load ptr, ptr %t2, align 8
  store ptr %v5, ptr %v6, align 8
  %v7 = load ptr, ptr %t2, align 8
  %v8 = getelementptr i8, ptr %v7, i64 8
  store ptr %v8, ptr %t5, align 8
  %v9 = load ptr, ptr %t5, align 8
  store i64 4, ptr %v9, align 8
  %v10 = load ptr, ptr %t2, align 8
  call void @llvm.memcpy.p0.p0.i64(ptr %a0, ptr %v10, i64 16, i1 false)
  %v11 = load [2 x i64], ptr %a0, align 8
  %v12 = call ptr (i64, [2 x i64]) @anti.lang.Error.new(i64 0, [2 x i64] %v11)
  store ptr %v12, ptr %t6, align 8
  %v13 = load ptr, ptr %t6, align 8
  %v14 = getelementptr i8, ptr %v13, i64 40
  store ptr %v14, ptr %t7, align 8
  %v15 = load ptr, ptr %t7, align 8
  %v16 = getelementptr i8, ptr %v15, i64 16
  store ptr %v16, ptr %t8, align 8
  %v17 = load ptr, ptr %t8, align 8
  %v18 = load i64, ptr %v17, align 8
  store i64 %v18, ptr %t9, align 8
  %v19 = load i64, ptr %t9, align 8
  %v20 = icmp eq i64 %v19, 0
  %v21 = zext i1 %v20 to i8
  store i8 %v21, ptr %t10, align 1
  %v22 = load i8, ptr %t10, align 1
  %v23 = trunc i8 %v22 to i1
  br i1 %v23, label %b3, label %b5

b2:
  %v24 = load ptr, ptr %t0, align 8
  %v25 = call i64 (ptr) @size(ptr %v24)
  store i64 %v25, ptr %t11, align 8
  %v26 = load i64, ptr %t11, align 8
  %v27 = load ptr, ptr %t1, align 8
  store i64 %v26, ptr %v27, align 8
  ret ptr null

b3:
  store ptr @fatal_call.4, ptr %t12, align 8
  %v28 = load ptr, ptr %t7, align 8
  %v29 = load ptr, ptr %t12, align 8
  call void @llvm.memcpy.p0.p0.i64(ptr %v28, ptr %v29, i64 64, i1 false)
  %v30 = call i8 () @anti_rt_backtrace_on()
  store i8 %v30, ptr %t13, align 1
  %v31 = load i8, ptr %t13, align 1
  %v32 = trunc i8 %v31 to i1
  br i1 %v32, label %b4, label %b5

b4:
  %v33 = call ptr (i64) @anti.lang.StackTrace.capture(i64 0)
  store ptr %v33, ptr %t14, align 8
  %v34 = load ptr, ptr %t6, align 8
  %v35 = getelementptr i8, ptr %v34, i64 104
  store ptr %v35, ptr %t15, align 8
  %v36 = load ptr, ptr %t14, align 8
  %v37 = load ptr, ptr %t15, align 8
  store ptr %v36, ptr %v37, align 8
  br label %b5

b5:
  %v38 = load ptr, ptr %t6, align 8
  ret ptr %v38
}

define hidden noundef i64 @fatal_call.pick(ptr noundef %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca i8, align 1
  %t4 = alloca i64, align 8
  %s1 = alloca [8 x i8], align 8
  store ptr %p0, ptr %t0, align 8
  store ptr %s1, ptr %t1, align 8
  call void @llvm.lifetime.start.p0(ptr %s1)
  %v0 = load ptr, ptr %t0, align 8
  %v1 = load ptr, ptr %t1, align 8
  %v2 = call ptr (ptr, ptr) @fatal_call.checked(ptr %v0, ptr %v1)
  store ptr %v2, ptr %t2, align 8
  %v3 = load ptr, ptr %t2, align 8
  %v4 = icmp eq ptr %v3, null
  %v5 = zext i1 %v4 to i8
  store i8 %v5, ptr %t3, align 1
  %v6 = load i8, ptr %t3, align 1
  %v7 = trunc i8 %v6 to i1
  br i1 %v7, label %b2, label %b1

b1:
  %v8 = load ptr, ptr %t2, align 8
  call void (ptr) @anti.lang.Error.fatal(ptr %v8)
  unreachable

b2:
  %v9 = load ptr, ptr %t1, align 8
  %v10 = load i64, ptr %v9, align 8, !tbaa !15
  store i64 %v10, ptr %t4, align 8
  %v11 = load i64, ptr %t4, align 8
  ret i64 %v11
}

define hidden void @fatal_call.stop(i64 noundef %p0) noreturn cold #0 {
b0:
  %t0 = alloca i64, align 8
  %t1 = alloca i32, align 4
  %t2 = alloca i64, align 8
  %t3 = alloca i8, align 1
  %t4 = alloca ptr, align 8
  %t5 = alloca i32, align 4
  store i64 %p0, ptr %t0, align 8
  %v0 = load i64, ptr %t0, align 8
  %v1 = trunc i64 %v0 to i32
  store i32 %v1, ptr %t1, align 4
  %v2 = load i32, ptr %t1, align 4
  %v3 = sext i32 %v2 to i64
  store i64 %v3, ptr %t2, align 8
  %v4 = load i64, ptr %t2, align 8
  %v5 = load i64, ptr %t0, align 8
  %v6 = icmp eq i64 %v4, %v5
  %v7 = zext i1 %v6 to i8
  store i8 %v7, ptr %t3, align 1
  %v8 = load i8, ptr %t3, align 1
  %v9 = trunc i8 %v8 to i1
  br i1 %v9, label %b2, label %b1, !prof !4

b1:
  store ptr @fatal_call.5, ptr %t4, align 8
  %v10 = load ptr, ptr %t4, align 8
  %v11 = load i64, ptr %t0, align 8
  call void (ptr, i64, i32, i64, i64) @anti_rt_check_failed(ptr %v10, i64 46, i32 2, i64 %v11, i64 0)
  unreachable

b2:
  %v12 = load i64, ptr %t0, align 8
  %v13 = trunc i64 %v12 to i32
  store i32 %v13, ptr %t5, align 4
  %v14 = load i32, ptr %t5, align 4
  call void (i32) @anti_rt_exit(i32 %v14)
  unreachable
}

@anti_lang_Object_descriptor = external global [0 x i8], align 1
@anti_rt_lang_module = external global [0 x i8], align 1
@anti_rt_empty = external global [0 x i8], align 1
@fatal_call.0 = hidden constant <{ [5 x i8] }> <{ [5 x i8] c"none\00" }>, align 1
@fatal_call.1 = hidden constant <{ [16 x i8] }> <{ [16 x i8] c"fatal_call.anti\00" }>, align 1
@fatal_call.2 = hidden constant <{ [19 x i8] }> <{ [19 x i8] c"fatal_call.checked\00" }>, align 1
@fatal_call.3 = hidden constant <{ [11 x i8] }> <{ [11 x i8] c"fatal_call\00" }>, align 1
@fatal_call.4 = hidden constant <{ ptr, [24 x i8], ptr, [8 x i8], ptr, [8 x i8] }> <{ ptr @fatal_call.1, [24 x i8] c"\0F\00\00\00\00\00\00\00\0F\00\00\00\00\00\00\00\03\00\00\00\00\00\00\00", ptr @fatal_call.2, [8 x i8] c"\12\00\00\00\00\00\00\00", ptr @fatal_call.3, [8 x i8] c"\0A\00\00\00\00\00\00\00" }>, align 8
@fatal_call.5 = hidden constant <{ [47 x i8] }> <{ [47 x i8] c"fatal_call.anti:28: value out of range for i32\00" }>, align 1

declare void @anti_rt_exit(i32 noundef) noreturn cold #1
declare noundef ptr @anti.lang.StackTrace.capture(i64 noundef) #1
declare noundef ptr @anti.lang.Error.new(i64 noundef, [2 x i64]) #1
declare void @anti.lang.Error.fatal(ptr noundef nonnull dereferenceable(128)) noreturn cold #1
declare void @anti_rt_check_failed(ptr noundef, i64 noundef, i32 noundef, i64 noundef, i64 noundef) noreturn cold #1
declare noundef i64 @size(ptr noundef) #1
declare noundef i8 @anti_rt_backtrace_on() #1
declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)
declare void @llvm.lifetime.start.p0(ptr)

attributes #0 = { nounwind "frame-pointer"="non-leaf" "target-cpu"="generic" "target-features"="+bti,+ccidx,+complxnum,+crc,+dit,+dotprod,+flagm,+fp-armv8,+fp16fml,+fullfp16,+jsconv,+lse,+neon,+pauth,+predres,+ras,+rcpc,+rdm,+sb,+ssbs,+v8.1a,+v8.2a,+v8.3a,+v8.4a,+v8.5a,+v8a,-fmv" "tune-cpu"="apple-m1" }
attributes #1 = { nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}
!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{!"antic VERSION"}
!4 = !{!"branch_weights", i32 2000, i32 1}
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
