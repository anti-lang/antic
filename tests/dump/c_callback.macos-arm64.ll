source_filename = "c_callback"
target datalayout = "e-m:o-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-n32:64-S128-Fn32"
target triple = "arm64-apple-macos11.0"

define dso_local noundef float @run(ptr noundef %p0, float noundef %p1) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca float, align 4
  %t2 = alloca float, align 4
  store ptr %p0, ptr %t0, align 8
  store float %p1, ptr %t1, align 4
  %v0 = load ptr, ptr %t0, align 8
  %v1 = load float, ptr %t1, align 4
  %v2 = fcmp uno float %v1, 0.0
  %v3 = select i1 %v2, float 0x7FF8000000000000, float %v1
  %v4 = call float (float) %v0(float %v3)
  store float %v4, ptr %t2, align 4
  %v5 = load float, ptr %t2, align 4
  %v6 = fcmp uno float %v5, 0.0
  %v7 = select i1 %v6, float 0x7FF8000000000000, float %v5
  ret float %v7
}

define internal noundef i64 @c_callback.main() noinline #0 {
b0:
  ret i64 0
}

@anti.rt.main = alias i64 (), ptr @c_callback.main

@llvm.compiler.used = appending global [1 x ptr] [ptr @c_callback.main], section "llvm.metadata"

declare noundef float @c_callback.fn.0(float noundef) #1

attributes #0 = { nounwind "frame-pointer"="non-leaf" "target-cpu"="generic" "target-features"="+bti,+ccidx,+complxnum,+crc,+dit,+dotprod,+flagm,+fp-armv8,+fp16fml,+fullfp16,+jsconv,+lse,+neon,+pauth,+predres,+ras,+rcpc,+rdm,+sb,+ssbs,+v8.1a,+v8.2a,+v8.3a,+v8.4a,+v8.5a,+v8a,-fmv" "tune-cpu"="apple-m1" "no-builtin-run" }
attributes #1 = { nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}
!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{!"antic VERSION"}
