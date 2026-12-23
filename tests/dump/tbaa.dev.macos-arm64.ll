source_filename = "tbaa"
target datalayout = "e-m:o-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-n32:64-S128-Fn32"
target triple = "arm64-apple-macos11.0"

define hidden noundef double @tbaa.field(ptr noundef nonnull dereferenceable(24) %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca double, align 8
  store ptr %p0, ptr %t0, align 8
  %v0 = load ptr, ptr %t0, align 8
  store i64 1, ptr %v0, align 8, !tbaa !23
  %v1 = load ptr, ptr %t0, align 8
  %v2 = getelementptr inbounds i8, ptr %v1, i64 8
  store ptr %v2, ptr %t1, align 8
  %v3 = load ptr, ptr %t1, align 8
  %v4 = load double, ptr %v3, align 8, !tbaa !24
  store double %v4, ptr %t2, align 8
  %v5 = load double, ptr %t2, align 8
  ret double %v5
}

define hidden noundef zeroext i16 @tbaa.element([2 x i64] %p0.0, i64 noundef %p1) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca i64, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca i64, align 8
  %t4 = alloca ptr, align 8
  %t5 = alloca i8, align 1
  %t6 = alloca ptr, align 8
  %t7 = alloca i64, align 8
  %t8 = alloca ptr, align 8
  %t9 = alloca i16, align 2
  %a0 = alloca [16 x i8], align 8
  store [2 x i64] %p0.0, ptr %a0, align 8
  store ptr %a0, ptr %t0, align 8
  store i64 %p1, ptr %t1, align 8
  %v0 = load ptr, ptr %t0, align 8
  %v1 = getelementptr i8, ptr %v0, i64 8
  store ptr %v1, ptr %t2, align 8
  %v2 = load ptr, ptr %t2, align 8
  %v3 = load i64, ptr %v2, align 8
  store i64 %v3, ptr %t3, align 8
  %v4 = load ptr, ptr %t0, align 8
  %v5 = load ptr, ptr %v4, align 8
  store ptr %v5, ptr %t4, align 8
  %v6 = load i64, ptr %t1, align 8
  %v7 = load i64, ptr %t3, align 8
  %v8 = icmp ult i64 %v6, %v7
  %v9 = zext i1 %v8 to i8
  store i8 %v9, ptr %t5, align 1
  %v10 = load i8, ptr %t5, align 1
  %v11 = trunc i8 %v10 to i1
  br i1 %v11, label %b2, label %b1, !prof !4

b1:
  store ptr @tbaa.27, ptr %t6, align 8
  %v12 = load ptr, ptr %t6, align 8
  %v13 = load i64, ptr %t1, align 8
  %v14 = load i64, ptr %t3, align 8
  call void (ptr, i64, i32, i64, i64) @anti_rt_check_failed(ptr %v12, i64 35, i32 0, i64 %v13, i64 %v14)
  unreachable

b2:
  %v15 = load i64, ptr %t1, align 8
  %v16 = and i64 1, 63
  %v17 = shl i64 %v15, %v16
  store i64 %v17, ptr %t7, align 8
  %v18 = load ptr, ptr %t4, align 8
  %v19 = load i64, ptr %t7, align 8
  %v20 = getelementptr i8, ptr %v18, i64 %v19
  store ptr %v20, ptr %t8, align 8
  %v21 = load ptr, ptr %t8, align 8
  %v22 = load i16, ptr %v21, align 2, !tbaa !14
  store i16 %v22, ptr %t9, align 2
  %v23 = load i16, ptr %t9, align 2
  ret i16 %v23
}

define hidden noundef ptr @tbaa.pointer(ptr noundef nonnull dereferenceable(8) %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  store ptr %p0, ptr %t0, align 8
  %v0 = load ptr, ptr %t0, align 8
  %v1 = load ptr, ptr %v0, align 8, !tbaa !19
  store ptr %v1, ptr %t1, align 8
  %v2 = load ptr, ptr %t1, align 8
  ret ptr %v2
}

define hidden noundef i64 @tbaa.base(ptr noundef nonnull dereferenceable(24) %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca i64, align 8
  store ptr %p0, ptr %t0, align 8
  %v0 = load ptr, ptr %t0, align 8
  %v1 = getelementptr inbounds i8, ptr %v0, i64 16
  store ptr %v1, ptr %t1, align 8
  %v2 = load ptr, ptr %t1, align 8
  store i32 2, ptr %v2, align 4, !tbaa !25
  %v3 = load ptr, ptr %t0, align 8
  %v4 = getelementptr inbounds i8, ptr %v3, i64 8
  store ptr %v4, ptr %t2, align 8
  %v5 = load ptr, ptr %t2, align 8
  %v6 = load i64, ptr %v5, align 8, !tbaa !26
  store i64 %v6, ptr %t3, align 8
  %v7 = load i64, ptr %t3, align 8
  ret i64 %v7
}

define hidden noundef i64 @tbaa.view(ptr noundef nonnull dereferenceable(24) %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca i64, align 8
  store ptr %p0, ptr %t0, align 8
  %v0 = load ptr, ptr %t0, align 8
  %v1 = load i64, ptr %v0, align 8
  store i64 %v1, ptr %t1, align 8
  %v2 = load i64, ptr %t1, align 8
  ret i64 %v2
}

define hidden noundef zeroext range(i8 0, 2) i8 @tbaa.bytes(ptr noundef nonnull dereferenceable(24) %p0, ptr noundef nonnull dereferenceable(1) %p1) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca i8, align 1
  store ptr %p0, ptr %t0, align 8
  store ptr %p1, ptr %t1, align 8
  %v0 = load ptr, ptr %t1, align 8
  store i8 0, ptr %v0, align 1
  %v1 = load ptr, ptr %t0, align 8
  %v2 = getelementptr inbounds i8, ptr %v1, i64 16
  store ptr %v2, ptr %t2, align 8
  %v3 = load ptr, ptr %t2, align 8
  %v4 = load i8, ptr %v3, align 1, !range !5
  store i8 %v4, ptr %t3, align 1
  %v5 = load i8, ptr %t3, align 1
  ret i8 %v5
}

define hidden noundef double @tbaa.word(ptr noundef nonnull dereferenceable(8) %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca double, align 8
  store ptr %p0, ptr %t0, align 8
  %v0 = load ptr, ptr %t0, align 8
  store i64 3, ptr %v0, align 8
  %v1 = load ptr, ptr %t0, align 8
  %v2 = load double, ptr %v1, align 8
  store double %v2, ptr %t1, align 8
  %v3 = load double, ptr %t1, align 8
  ret double %v3
}

define hidden void @tbaa.Box.destroy(ptr noundef %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  store ptr %p0, ptr %t0, align 8
  ret void
}

define hidden void @tbaa.Box.init$3awritten(ptr noundef %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  store ptr %p0, ptr %t0, align 8
  store ptr @tbaa.Box.table$3awritten, ptr %t1, align 8
  %v0 = load ptr, ptr %t1, align 8
  %v1 = load ptr, ptr %t0, align 8
  store ptr %v0, ptr %v1, align 8
  %v2 = load ptr, ptr %t0, align 8
  %v3 = getelementptr i8, ptr %v2, i64 8
  store ptr %v3, ptr %t2, align 8
  %v4 = load ptr, ptr %t2, align 8
  store i64 0, ptr %v4, align 8
  ret void
}

define hidden void @tbaa.Big.destroy(ptr noundef %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  store ptr %p0, ptr %t0, align 8
  ret void
}

define hidden void @tbaa.Big.init$3awritten(ptr noundef %p0) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca ptr, align 8
  store ptr %p0, ptr %t0, align 8
  store ptr @tbaa.Big.table$3awritten, ptr %t1, align 8
  %v0 = load ptr, ptr %t1, align 8
  %v1 = load ptr, ptr %t0, align 8
  store ptr %v0, ptr %v1, align 8
  %v2 = load ptr, ptr %t0, align 8
  %v3 = getelementptr i8, ptr %v2, i64 16
  store ptr %v3, ptr %t2, align 8
  %v4 = load ptr, ptr %t2, align 8
  store i32 0, ptr %v4, align 4
  %v5 = load ptr, ptr %t0, align 8
  %v6 = getelementptr i8, ptr %v5, i64 8
  store ptr %v6, ptr %t3, align 8
  %v7 = load ptr, ptr %t3, align 8
  store i64 0, ptr %v7, align 8
  ret void
}

@tbaa.Box.table$3awritten = hidden constant <{ ptr, ptr, ptr, ptr }> <{ ptr @tbaa.Box.descriptor$3awritten, ptr @anti_lang_Object_type_name, ptr @anti_lang_Object_to_text, ptr @tbaa.Box.destroy }>, align 8
@tbaa.Box.descriptor$3awritten = hidden constant <{ ptr, [8 x i8], ptr, [16 x i8], ptr, [32 x i8] }> <{ ptr @tbaa.2, [8 x i8] c"\08\00\00\00\00\00\00\00", ptr @anti_lang_Object_descriptor, [16 x i8] c"\10\00\00\00\00\00\00\00\01\00\00\00\00\00\00\00", ptr @tbaa.Box.ancestors$3awritten, [32 x i8] zeroinitializer }>, align 8
@tbaa.2 = hidden constant <{ [9 x i8] }> <{ [9 x i8] c"tbaa.Box\00" }>, align 1
@anti_lang_Object_descriptor = external global [0 x i8], align 1
@tbaa.Box.ancestors$3awritten = hidden constant <{ ptr, ptr }> <{ ptr @anti_lang_Object_descriptor, ptr @tbaa.Box.descriptor$3awritten }>, align 8
@tbaa.Big.table$3awritten = hidden constant <{ ptr, ptr, ptr, ptr }> <{ ptr @tbaa.Big.descriptor$3awritten, ptr @anti_lang_Object_type_name, ptr @anti_lang_Object_to_text, ptr @tbaa.Big.destroy }>, align 8
@tbaa.Big.descriptor$3awritten = hidden constant <{ ptr, [8 x i8], ptr, [16 x i8], ptr, [32 x i8] }> <{ ptr @tbaa.6, [8 x i8] c"\08\00\00\00\00\00\00\00", ptr @tbaa.Box.descriptor$3awritten, [16 x i8] c"\18\00\00\00\00\00\00\00\02\00\00\00\00\00\00\00", ptr @tbaa.Big.ancestors$3awritten, [32 x i8] zeroinitializer }>, align 8
@tbaa.6 = hidden constant <{ [9 x i8] }> <{ [9 x i8] c"tbaa.Big\00" }>, align 1
@tbaa.Big.ancestors$3awritten = hidden constant <{ ptr, ptr, ptr }> <{ ptr @anti_lang_Object_descriptor, ptr @tbaa.Box.descriptor$3awritten, ptr @tbaa.Big.descriptor$3awritten }>, align 8
@tbaa.Point.descriptor = hidden constant <{ ptr, [48 x i8], ptr, [16 x i8] }> <{ ptr @tbaa.9, [48 x i8] c"\05\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\18\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\03\00\00\00\00\00\00\00", ptr @tbaa.Point.fields, [16 x i8] zeroinitializer }>, align 8
@tbaa.9 = hidden constant <{ [6 x i8] }> <{ [6 x i8] c"Point\00" }>, align 1
@tbaa.10 = hidden constant <{ [2 x i8] }> <{ [2 x i8] c"x\00" }>, align 1
@tbaa.11 = hidden constant <{ [2 x i8] }> <{ [2 x i8] c"y\00" }>, align 1
@tbaa.12 = hidden constant <{ [3 x i8] }> <{ [3 x i8] c"on\00" }>, align 1
@tbaa.Point.fields = hidden constant <{ ptr, [40 x i8], ptr, [40 x i8], ptr, [40 x i8] }> <{ ptr @tbaa.10, [40 x i8] c"\01\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\06\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @tbaa.11, [40 x i8] c"\01\00\00\00\00\00\00\00\08\00\00\00\00\00\00\00\0F\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @tbaa.12, [40 x i8] c"\02\00\00\00\00\00\00\00\10\00\00\00\00\00\00\00\01\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00" }>, align 8
@tbaa.Point.shape$3awritten = hidden constant <{ [56 x i8], ptr, [16 x i8], ptr, [8 x i8], ptr, [64 x i8] }> <{ [56 x i8] c"\11\00\00\00\00\00\00\00\18\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\03\00\00\00\00\00\00\00", ptr @tbaa.Point.shape$3awritten.fields, [16 x i8] zeroinitializer, ptr @tbaa.15, [8 x i8] c"\0A\00\00\00\00\00\00\00", ptr @tbaa.Point.descriptor, [64 x i8] zeroinitializer }>, align 8
@tbaa.15 = hidden constant <{ [11 x i8] }> <{ [11 x i8] c"tbaa.Point\00" }>, align 1
@tbaa.shape.int = hidden constant <{ [168 x i8] }> <{ [168 x i8] c"\03\00\00\00\00\00\00\00\08\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00" }>, align 8
@tbaa.shape.f64 = hidden constant <{ [168 x i8] }> <{ [168 x i8] c"\05\00\00\00\00\00\00\00\08\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00" }>, align 8
@tbaa.shape.bool = hidden constant <{ [168 x i8] }> <{ [168 x i8] c"\01\00\00\00\00\00\00\00\01\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00" }>, align 8
@tbaa.Point.shape$3awritten.fields = hidden constant <{ ptr, [16 x i8], ptr, [16 x i8], ptr, [16 x i8], ptr, [16 x i8], ptr, [16 x i8], ptr, [16 x i8] }> <{ ptr @tbaa.10, [16 x i8] c"\01\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @tbaa.shape.int, [16 x i8] c"\02\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @tbaa.11, [16 x i8] c"\01\00\00\00\00\00\00\00\08\00\00\00\00\00\00\00", ptr @tbaa.shape.f64, [16 x i8] c"\02\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @tbaa.12, [16 x i8] c"\02\00\00\00\00\00\00\00\10\00\00\00\00\00\00\00", ptr @tbaa.shape.bool, [16 x i8] c"\02\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00" }>, align 8
@tbaa.Box.shape$3awritten = hidden constant <{ [56 x i8], ptr, [16 x i8], ptr, [8 x i8], ptr, [8 x i8], ptr, [48 x i8] }> <{ [56 x i8] c"\12\00\00\00\00\00\00\00\10\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\01\00\00\00\00\00\00\00", ptr @tbaa.Box.shape$3awritten.fields, [16 x i8] zeroinitializer, ptr @tbaa.2, [8 x i8] c"\08\00\00\00\00\00\00\00", ptr @tbaa.Box.descriptor$3awritten, [8 x i8] zeroinitializer, ptr @tbaa.Box.init$3awritten, [48 x i8] zeroinitializer }>, align 8
@tbaa.21 = hidden constant <{ [2 x i8] }> <{ [2 x i8] c"n\00" }>, align 1
@tbaa.Box.shape$3awritten.fields = hidden constant <{ ptr, [16 x i8], ptr, [16 x i8] }> <{ ptr @tbaa.21, [16 x i8] c"\01\00\00\00\00\00\00\00\08\00\00\00\00\00\00\00", ptr @tbaa.shape.int, [16 x i8] zeroinitializer }>, align 8
@tbaa.Big.shape$3awritten = hidden constant <{ [56 x i8], ptr, [16 x i8], ptr, [8 x i8], ptr, ptr, ptr, [48 x i8] }> <{ [56 x i8] c"\12\00\00\00\00\00\00\00\18\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\01\00\00\00\00\00\00\00", ptr @tbaa.Big.shape$3awritten.fields, [16 x i8] zeroinitializer, ptr @tbaa.6, [8 x i8] c"\08\00\00\00\00\00\00\00", ptr @tbaa.Big.descriptor$3awritten, ptr @tbaa.Box.shape$3awritten, ptr @tbaa.Big.init$3awritten, [48 x i8] zeroinitializer }>, align 8
@tbaa.24 = hidden constant <{ [2 x i8] }> <{ [2 x i8] c"m\00" }>, align 1
@tbaa.shape.i32 = hidden constant <{ [168 x i8] }> <{ [168 x i8] c"\03\00\00\00\00\00\00\00\04\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00" }>, align 8
@tbaa.Big.shape$3awritten.fields = hidden constant <{ ptr, [16 x i8], ptr, [16 x i8] }> <{ ptr @tbaa.24, [16 x i8] c"\01\00\00\00\00\00\00\00\10\00\00\00\00\00\00\00", ptr @tbaa.shape.i32, [16 x i8] zeroinitializer }>, align 8
@tbaa.27 = hidden constant <{ [36 x i8] }> <{ [36 x i8] c"index out of bounds\00tbaa.anti:38:11\00" }>, align 1

declare [2 x i64] @anti_lang_Object_type_name(ptr noundef nonnull dereferenceable(8)) #1
declare void @anti_lang_Object_to_text(ptr noundef nonnull dereferenceable(8), [2 x i64]) #1
declare void @anti_rt_check_failed(ptr noundef, i64 noundef, i32 noundef, i64 noundef, i64 noundef) noreturn cold #1

attributes #0 = { nounwind "frame-pointer"="non-leaf" "target-cpu"="generic" "target-features"="+bti,+ccidx,+complxnum,+crc,+dit,+dotprod,+flagm,+fp-armv8,+fp16fml,+fullfp16,+jsconv,+lse,+neon,+pauth,+predres,+ras,+rcpc,+rdm,+sb,+ssbs,+v8.1a,+v8.2a,+v8.3a,+v8.4a,+v8.5a,+v8a,-fmv" "tune-cpu"="apple-m1" }
attributes #1 = { nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}
!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{!"antic VERSION"}
!4 = !{!"branch_weights", i32 2000, i32 1}
!5 = !{i8 0, i8 2}
!6 = !{!"anti"}
!7 = !{!"byte", !6, i64 0}
!8 = !{!"i16", !7, i64 0}
!9 = !{!"i32", !7, i64 0}
!10 = !{!"i64", !7, i64 0}
!11 = !{!"f32", !7, i64 0}
!12 = !{!"f64", !7, i64 0}
!13 = !{!"ptr", !7, i64 0}
!14 = !{!8, !8, i64 0}
!15 = !{!9, !9, i64 0}
!16 = !{!10, !10, i64 0}
!17 = !{!11, !11, i64 0}
!18 = !{!12, !12, i64 0}
!19 = !{!13, !13, i64 0}
!20 = !{!"tbaa.Point", !10, i64 0, !12, i64 8}
!21 = !{!"tbaa.Big", !9, i64 16}
!22 = !{!"tbaa.Box", !10, i64 8}
!23 = !{!20, !10, i64 0}
!24 = !{!20, !12, i64 8}
!25 = !{!21, !9, i64 16}
!26 = !{!22, !10, i64 8}
