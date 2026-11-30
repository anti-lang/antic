source_filename = "plugin_host_f16"
target datalayout = "e-m:o-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-apple-macos11.0"

define noundef i64 @plugin_host_f16.main() noinline #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca ptr, align 8
  %t4 = alloca ptr, align 8
  %t5 = alloca i8, align 1
  %t6 = alloca ptr, align 8
  %s0 = alloca [8 x i8], align 8
  %s1 = alloca [16 x i8], align 8
  %a0 = alloca [16 x i8], align 8
  store ptr %s0, ptr %t0, align 8
  store ptr %s1, ptr %t1, align 8
  call void @llvm.lifetime.start.p0(ptr %s0)
  store ptr @plugin_host_f16.0, ptr %t2, align 8
  %v0 = load ptr, ptr %t2, align 8
  %v1 = load ptr, ptr %t1, align 8
  store ptr %v0, ptr %v1, align 8
  %v2 = load ptr, ptr %t1, align 8
  %v3 = getelementptr i8, ptr %v2, i64 8
  store ptr %v3, ptr %t3, align 8
  %v4 = load ptr, ptr %t3, align 8
  store i64 6, ptr %v4, align 8
  %v5 = load ptr, ptr %t1, align 8
  call void @llvm.memcpy.p0.p0.i64(ptr %a0, ptr %v5, i64 16, i1 false)
  %v6 = load i64, ptr %a0, align 8
  %v7 = getelementptr i8, ptr %a0, i64 8
  %v8 = load i64, ptr %v7, align 8
  %v9 = load ptr, ptr %t0, align 8
  %v10 = call ptr (i64, i64, ptr) @anti.plugin.load(i64 %v6, i64 %v8, ptr %v9)
  store ptr %v10, ptr %t4, align 8
  %v11 = load ptr, ptr %t4, align 8
  %v12 = icmp eq ptr %v11, null
  %v13 = zext i1 %v12 to i8
  store i8 %v13, ptr %t5, align 1
  %v14 = load i8, ptr %t5, align 1
  %v15 = trunc i8 %v14 to i1
  br i1 %v15, label %b2, label %b1

b1:
  store ptr @anti.lang.Error.descriptor$3awritten, ptr %t6, align 8
  %v16 = load ptr, ptr %t4, align 8
  %v17 = load ptr, ptr %t6, align 8
  call void (ptr, ptr) @anti_rt_delete(ptr %v16, ptr %v17)
  ret i64 1

b2:
  ret i64 0
}

@anti.rt.main = alias i64 (), ptr @plugin_host_f16.main

@anti.lang.StackTrace.descriptor$3awritten = external global [0 x i8], align 1
@anti_lang_Object_descriptor = external global [0 x i8], align 1
@anti_rt_lang_module = external global [0 x i8], align 1
@anti.lang.Error.descriptor$3awritten = external global [0 x i8], align 1
@anti.lang.NoneDereference.descriptor$3awritten = external global [0 x i8], align 1
@anti.lang.Trace.descriptor$3awritten = external global [0 x i8], align 1
@anti.plugin.Library.descriptor$3awritten = external global [0 x i8], align 1
@plugin_host_f16.0 = constant <{ [7 x i8] }> <{ [7 x i8] c"shapes\00" }>, align 1
@anti.rt.registry.0 = constant <{ [10 x i8] }> <{ [10 x i8] c"anti.lang\00" }>, align 1
@anti.rt.registry.1 = constant <{ [12 x i8] }> <{ [12 x i8] c"anti.plugin\00" }>, align 1
@anti.rt.registry.classes = constant <{ ptr, ptr, ptr, [16 x i8], ptr, ptr, ptr, [16 x i8], ptr, ptr, ptr, [16 x i8], ptr, ptr, ptr, [16 x i8], ptr, ptr, ptr, [16 x i8] }> <{ ptr @anti.lang.StackTrace.descriptor$3awritten, ptr @anti.lang.StackTrace.init$3awritten, ptr @anti.rt.registry.0, [16 x i8] c"\09\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @anti.lang.Error.descriptor$3awritten, ptr @anti.lang.Error.init$3awritten, ptr @anti.rt.registry.0, [16 x i8] c"\09\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @anti.lang.NoneDereference.descriptor$3awritten, ptr @anti.lang.NoneDereference.init$3awritten, ptr @anti.rt.registry.0, [16 x i8] c"\09\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @anti.lang.Trace.descriptor$3awritten, ptr @anti.lang.Trace.init$3awritten, ptr @anti.rt.registry.0, [16 x i8] c"\09\00\00\00\00\00\00\00\00\00\00\00\00\00\00\00", ptr @anti.plugin.Library.descriptor$3awritten, ptr @anti.plugin.Library.init$3awritten, ptr @anti.rt.registry.1, [16 x i8] c"\0B\00\00\00\00\00\00\00\01\00\00\00\00\00\00\00" }>, align 8
@anti_rt_registry = dso_local constant <{ [8 x i8], ptr }> <{ [8 x i8] c"\05\00\00\00\00\00\00\00", ptr @anti.rt.registry.classes }>, align 8
@anti_rt_backtrace_default = dso_local constant <{ [8 x i8] }> <{ [8 x i8] c"\01\00\00\00\00\00\00\00" }>, align 8
@anti_rt_slots = dso_local constant <{ [24 x i8] }> zeroinitializer, align 8
@anti_rt_injectable = dso_local constant <{ [16 x i8] }> zeroinitializer, align 8
@anti_rt_trampolines = dso_local constant <{ [16 x i8] }> zeroinitializer, align 8
@anti.f16 = private constant [2 x ptr] [ptr @anti_rt_f16_to_f32, ptr @anti_rt_f32_to_f16]
@llvm.used = appending global [1 x ptr] [ptr @anti.f16], section "llvm.metadata"
@llvm.compiler.used = appending global [1 x ptr] [ptr @plugin_host_f16.main], section "llvm.metadata"

declare void @anti.lang.StackTrace.init$3awritten(ptr noundef) #1
declare void @anti.lang.Error.init$3awritten(ptr noundef) #1
declare void @anti.lang.NoneDereference.init$3awritten(ptr noundef) #1
declare void @anti.lang.Trace.init$3awritten(ptr noundef) #1
declare void @anti_rt_delete(ptr noundef, ptr noundef) #1
declare noundef ptr @anti.plugin.load(i64, i64, ptr noundef nonnull dereferenceable(8)) #1
declare void @anti.plugin.Library.init$3awritten(ptr noundef) #1
declare void @llvm.lifetime.start.p0(ptr)
declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)
declare float @anti_rt_f16_to_f32(i32) memory(none) willreturn nosync nofree
declare i32 @anti_rt_f32_to_f16(float) memory(none) willreturn nosync nofree

attributes #0 = { nounwind "frame-pointer"="non-leaf" "target-cpu"="x86-64-v2" "target-features"="+cmov,+crc32,+cx16,+cx8,+fxsr,+mmx,+popcnt,+sahf,+sse,+sse2,+sse3,+sse4.1,+sse4.2,+ssse3,+x87" }
attributes #1 = { nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}
!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{!"antic VERSION"}
