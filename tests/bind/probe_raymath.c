/* The ABI probe in C of raymath.h of the pinned raylib. */
#include "../binary_stdio.h"
#include "probe.h"

#include "raymath.h"

int main(void)
{
    RECORD("Vector2", struct Vector2);
    FIELD("Vector2.x", struct Vector2, .x, 1);
    FIELD("Vector2.y", struct Vector2, .y, 1);
    RECORD("Vector3", struct Vector3);
    FIELD("Vector3.x", struct Vector3, .x, 1);
    FIELD("Vector3.y", struct Vector3, .y, 1);
    FIELD("Vector3.z", struct Vector3, .z, 1);
    RECORD("Vector4", struct Vector4);
    FIELD("Vector4.x", struct Vector4, .x, 1);
    FIELD("Vector4.y", struct Vector4, .y, 1);
    FIELD("Vector4.z", struct Vector4, .z, 1);
    FIELD("Vector4.w", struct Vector4, .w, 1);
    RECORD("Matrix", struct Matrix);
    FIELD("Matrix.m0", struct Matrix, .m0, 1);
    FIELD("Matrix.m4", struct Matrix, .m4, 1);
    FIELD("Matrix.m8", struct Matrix, .m8, 1);
    FIELD("Matrix.m12", struct Matrix, .m12, 1);
    FIELD("Matrix.m1", struct Matrix, .m1, 1);
    FIELD("Matrix.m5", struct Matrix, .m5, 1);
    FIELD("Matrix.m9", struct Matrix, .m9, 1);
    FIELD("Matrix.m13", struct Matrix, .m13, 1);
    FIELD("Matrix.m2", struct Matrix, .m2, 1);
    FIELD("Matrix.m6", struct Matrix, .m6, 1);
    FIELD("Matrix.m10", struct Matrix, .m10, 1);
    FIELD("Matrix.m14", struct Matrix, .m14, 1);
    FIELD("Matrix.m3", struct Matrix, .m3, 1);
    FIELD("Matrix.m7", struct Matrix, .m7, 1);
    FIELD("Matrix.m11", struct Matrix, .m11, 1);
    FIELD("Matrix.m15", struct Matrix, .m15, 1);
    RECORD("float3", struct float3);
    FIELD("float3.v", struct float3, .v[0], 1);
    RECORD("float16", struct float16);
    FIELD("float16.v", struct float16, .v[0], 1);
    return 0;
}
