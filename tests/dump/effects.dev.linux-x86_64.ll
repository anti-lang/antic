source_filename = "effects"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

define hidden noundef i64 @effects.texts(i64 %p0.0, i64 %p0.1, i64 %p1.0, i64 %p1.1) #0 {
b0:
  %t0 = alloca ptr, align 8
  %t1 = alloca ptr, align 8
  %t2 = alloca ptr, align 8
  %t3 = alloca ptr, align 8
  %t4 = alloca i64, align 8
  %t5 = alloca ptr, align 8
  %t6 = alloca ptr, align 8
  %t7 = alloca i64, align 8
  %t8 = alloca i32, align 4
  %t9 = alloca i8, align 1
  %t10 = alloca ptr, align 8
  %t11 = alloca ptr, align 8
  %t12 = alloca i64, align 8
  %t13 = alloca i64, align 8
  %t14 = alloca ptr, align 8
  %t15 = alloca ptr, align 8
  %t16 = alloca i64, align 8
  %t17 = alloca ptr, align 8
  %t18 = alloca ptr, align 8
  %t19 = alloca i64, align 8
  %t20 = alloca i64, align 8
  %t21 = alloca i8, align 1
  %a0 = alloca [16 x i8], align 8
  %a1 = alloca [16 x i8], align 8
  store i64 %p0.0, ptr %a0, align 8
  %v0 = getelementptr i8, ptr %a0, i64 8
  store i64 %p0.1, ptr %v0, align 8
  store ptr %a0, ptr %t0, align 8
  store i64 %p1.0, ptr %a1, align 8
  %v1 = getelementptr i8, ptr %a1, i64 8
  store i64 %p1.1, ptr %v1, align 8
  store ptr %a1, ptr %t1, align 8
  %v2 = load ptr, ptr %t0, align 8
  %v3 = load ptr, ptr %v2, align 8
  store ptr %v3, ptr %t2, align 8
  %v4 = load ptr, ptr %t0, align 8
  %v5 = getelementptr i8, ptr %v4, i64 8
  store ptr %v5, ptr %t3, align 8
  %v6 = load ptr, ptr %t3, align 8
  %v7 = load i64, ptr %v6, align 8
  store i64 %v7, ptr %t4, align 8
  %v8 = load ptr, ptr %t1, align 8
  %v9 = load ptr, ptr %v8, align 8
  store ptr %v9, ptr %t5, align 8
  %v10 = load ptr, ptr %t1, align 8
  %v11 = getelementptr i8, ptr %v10, i64 8
  store ptr %v11, ptr %t6, align 8
  %v12 = load ptr, ptr %t6, align 8
  %v13 = load i64, ptr %v12, align 8
  store i64 %v13, ptr %t7, align 8
  %v14 = load ptr, ptr %t2, align 8
  %v15 = load i64, ptr %t4, align 8
  %v16 = load ptr, ptr %t5, align 8
  %v17 = load i64, ptr %t7, align 8
  %v18 = call i32 (ptr, i64, ptr, i64) @anti_rt_same_bytes(ptr %v14, i64 %v15, ptr %v16, i64 %v17)
  store i32 %v18, ptr %t8, align 4
  %v19 = load i32, ptr %t8, align 4
  %v20 = icmp ne i32 %v19, 0
  %v21 = zext i1 %v20 to i8
  store i8 %v21, ptr %t9, align 1
  %v22 = load i8, ptr %t9, align 1
  %v23 = trunc i8 %v22 to i1
  br i1 %v23, label %b1, label %b3

b1:
  ret i64 1

b2:
  %v24 = load ptr, ptr %t0, align 8
  %v25 = load ptr, ptr %v24, align 8
  store ptr %v25, ptr %t10, align 8
  %v26 = load ptr, ptr %t0, align 8
  %v27 = getelementptr i8, ptr %v26, i64 8
  store ptr %v27, ptr %t11, align 8
  %v28 = load ptr, ptr %t11, align 8
  %v29 = load i64, ptr %v28, align 8
  store i64 %v29, ptr %t12, align 8
  %v30 = load ptr, ptr %t10, align 8
  %v31 = load i64, ptr %t12, align 8
  %v32 = call i64 (ptr, i64) @anti_rt_hash_bytes(ptr %v30, i64 %v31)
  store i64 %v32, ptr %t13, align 8
  %v33 = load i64, ptr %t13, align 8
  ret i64 %v33

b3:
  %v34 = load ptr, ptr %t0, align 8
  %v35 = load ptr, ptr %v34, align 8
  store ptr %v35, ptr %t14, align 8
  %v36 = load ptr, ptr %t0, align 8
  %v37 = getelementptr i8, ptr %v36, i64 8
  store ptr %v37, ptr %t15, align 8
  %v38 = load ptr, ptr %t15, align 8
  %v39 = load i64, ptr %v38, align 8
  store i64 %v39, ptr %t16, align 8
  %v40 = load ptr, ptr %t1, align 8
  %v41 = load ptr, ptr %v40, align 8
  store ptr %v41, ptr %t17, align 8
  %v42 = load ptr, ptr %t1, align 8
  %v43 = getelementptr i8, ptr %v42, i64 8
  store ptr %v43, ptr %t18, align 8
  %v44 = load ptr, ptr %t18, align 8
  %v45 = load i64, ptr %v44, align 8
  store i64 %v45, ptr %t19, align 8
  %v46 = load ptr, ptr %t14, align 8
  %v47 = load i64, ptr %t16, align 8
  %v48 = load ptr, ptr %t17, align 8
  %v49 = load i64, ptr %t19, align 8
  %v50 = call i64 (ptr, i64, ptr, i64) @anti_rt_compare_bytes(ptr %v46, i64 %v47, ptr %v48, i64 %v49)
  store i64 %v50, ptr %t20, align 8
  %v51 = load i64, ptr %t20, align 8
  %v52 = icmp slt i64 %v51, 0
  %v53 = zext i1 %v52 to i8
  store i8 %v53, ptr %t21, align 1
  %v54 = load i8, ptr %t21, align 1
  %v55 = trunc i8 %v54 to i1
  br i1 %v55, label %b1, label %b2
}

declare noundef i32 @anti_rt_same_bytes(ptr noundef, i64 noundef, ptr noundef, i64 noundef) memory(argmem: read) willreturn nosync nofree #1
declare noundef i64 @anti_rt_compare_bytes(ptr noundef, i64 noundef, ptr noundef, i64 noundef) memory(argmem: read) willreturn nosync nofree #1
declare noundef i64 @anti_rt_hash_bytes(ptr noundef, i64 noundef) memory(argmem: read) willreturn nosync nofree #1

attributes #0 = { nounwind "frame-pointer"="non-leaf" "target-cpu"="x86-64-v2" "target-features"="+cmov,+crc32,+cx16,+cx8,+fxsr,+mmx,+popcnt,+sahf,+sse,+sse2,+sse3,+sse4.1,+sse4.2,+ssse3,+x87" }
attributes #1 = { nounwind }

!llvm.module.flags = !{!0, !1}
!llvm.ident = !{!2}
!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 8, !"PIC Level", i32 2}
!2 = !{!"antic VERSION"}
