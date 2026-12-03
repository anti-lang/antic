/* The ABI probe in C of the headers of the pinned raylib that anti.raylib
   binds, compiled with the definitions of the binding. */
#include "../binary_stdio.h"
#include "probe.h"

#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"
#include "rcamera.h"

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
    RECORD("Color", struct Color);
    FIELD("Color.r", struct Color, .r, 1);
    FIELD("Color.g", struct Color, .g, 1);
    FIELD("Color.b", struct Color, .b, 1);
    FIELD("Color.a", struct Color, .a, 1);
    RECORD("Rectangle", struct Rectangle);
    FIELD("Rectangle.x", struct Rectangle, .x, 1);
    FIELD("Rectangle.y", struct Rectangle, .y, 1);
    FIELD("Rectangle.width", struct Rectangle, .width, 1);
    FIELD("Rectangle.height", struct Rectangle, .height, 1);
    RECORD("Image", struct Image);
    FIELD("Image.width", struct Image, .width, 1);
    FIELD("Image.height", struct Image, .height, 1);
    FIELD("Image.mipmaps", struct Image, .mipmaps, 1);
    FIELD("Image.format", struct Image, .format, 1);
    RECORD("Texture", struct Texture);
    FIELD("Texture.id", struct Texture, .id, 1);
    FIELD("Texture.width", struct Texture, .width, 1);
    FIELD("Texture.height", struct Texture, .height, 1);
    FIELD("Texture.mipmaps", struct Texture, .mipmaps, 1);
    FIELD("Texture.format", struct Texture, .format, 1);
    RECORD("RenderTexture", struct RenderTexture);
    FIELD("RenderTexture.id", struct RenderTexture, .id, 1);
    FIELD("RenderTexture.texture", struct RenderTexture, .texture.id, 1);
    FIELD("RenderTexture.depth", struct RenderTexture, .depth.id, 1);
    RECORD("NPatchInfo", struct NPatchInfo);
    FIELD("NPatchInfo.source", struct NPatchInfo, .source.x, 1);
    FIELD("NPatchInfo.left", struct NPatchInfo, .left, 1);
    FIELD("NPatchInfo.top", struct NPatchInfo, .top, 1);
    FIELD("NPatchInfo.right", struct NPatchInfo, .right, 1);
    FIELD("NPatchInfo.bottom", struct NPatchInfo, .bottom, 1);
    FIELD("NPatchInfo.layout", struct NPatchInfo, .layout, 1);
    RECORD("GlyphInfo", struct GlyphInfo);
    FIELD("GlyphInfo.value", struct GlyphInfo, .value, 1);
    FIELD("GlyphInfo.offsetX", struct GlyphInfo, .offsetX, 1);
    FIELD("GlyphInfo.offsetY", struct GlyphInfo, .offsetY, 1);
    FIELD("GlyphInfo.advanceX", struct GlyphInfo, .advanceX, 1);
    FIELD("GlyphInfo.image", struct GlyphInfo, .image.width, 1);
    RECORD("Font", struct Font);
    FIELD("Font.baseSize", struct Font, .baseSize, 1);
    FIELD("Font.glyphCount", struct Font, .glyphCount, 1);
    FIELD("Font.glyphPadding", struct Font, .glyphPadding, 1);
    FIELD("Font.texture", struct Font, .texture.id, 1);
    RECORD("Camera3D", struct Camera3D);
    FIELD("Camera3D.position", struct Camera3D, .position.x, 1);
    FIELD("Camera3D.target", struct Camera3D, .target.x, 1);
    FIELD("Camera3D.up", struct Camera3D, .up.x, 1);
    FIELD("Camera3D.fovy", struct Camera3D, .fovy, 1);
    FIELD("Camera3D.projection", struct Camera3D, .projection, 1);
    RECORD("Camera2D", struct Camera2D);
    FIELD("Camera2D.offset", struct Camera2D, .offset.x, 1);
    FIELD("Camera2D.target", struct Camera2D, .target.x, 1);
    FIELD("Camera2D.rotation", struct Camera2D, .rotation, 1);
    FIELD("Camera2D.zoom", struct Camera2D, .zoom, 1);
    RECORD("Mesh", struct Mesh);
    FIELD("Mesh.vertexCount", struct Mesh, .vertexCount, 1);
    FIELD("Mesh.triangleCount", struct Mesh, .triangleCount, 1);
    FIELD("Mesh.boneCount", struct Mesh, .boneCount, 1);
    FIELD("Mesh.vaoId", struct Mesh, .vaoId, 1);
    RECORD("Shader", struct Shader);
    FIELD("Shader.id", struct Shader, .id, 1);
    RECORD("MaterialMap", struct MaterialMap);
    FIELD("MaterialMap.texture", struct MaterialMap, .texture.id, 1);
    FIELD("MaterialMap.color", struct MaterialMap, .color.r, 1);
    FIELD("MaterialMap.value", struct MaterialMap, .value, 1);
    RECORD("Material", struct Material);
    FIELD("Material.shader", struct Material, .shader.id, 1);
    FIELD("Material.params", struct Material, .params[0], 1);
    RECORD("Transform", struct Transform);
    FIELD("Transform.translation", struct Transform, .translation.x, 1);
    FIELD("Transform.rotation", struct Transform, .rotation.x, 1);
    FIELD("Transform.scale", struct Transform, .scale.x, 1);
    RECORD("BoneInfo", struct BoneInfo);
    FIELD("BoneInfo.name", struct BoneInfo, .name[0], 1);
    FIELD("BoneInfo.parent", struct BoneInfo, .parent, 1);
    RECORD("ModelSkeleton", struct ModelSkeleton);
    FIELD("ModelSkeleton.boneCount", struct ModelSkeleton, .boneCount, 1);
    RECORD("Model", struct Model);
    FIELD("Model.transform", struct Model, .transform.m0, 1);
    FIELD("Model.meshCount", struct Model, .meshCount, 1);
    FIELD("Model.materialCount", struct Model, .materialCount, 1);
    FIELD("Model.skeleton", struct Model, .skeleton.boneCount, 1);
    RECORD("ModelAnimation", struct ModelAnimation);
    FIELD("ModelAnimation.name", struct ModelAnimation, .name[0], 1);
    FIELD("ModelAnimation.boneCount", struct ModelAnimation, .boneCount, 1);
    FIELD("ModelAnimation.keyframeCount", struct ModelAnimation,
          .keyframeCount, 1);
    RECORD("Ray", struct Ray);
    FIELD("Ray.position", struct Ray, .position.x, 1);
    FIELD("Ray.direction", struct Ray, .direction.x, 1);
    RECORD("RayCollision", struct RayCollision);
    FIELD("RayCollision.hit", struct RayCollision, .hit, 1);
    FIELD("RayCollision.distance", struct RayCollision, .distance, 1);
    FIELD("RayCollision.point", struct RayCollision, .point.x, 1);
    FIELD("RayCollision.normal", struct RayCollision, .normal.x, 1);
    RECORD("BoundingBox", struct BoundingBox);
    FIELD("BoundingBox.min", struct BoundingBox, .min.x, 1);
    FIELD("BoundingBox.max", struct BoundingBox, .max.x, 1);
    RECORD("Wave", struct Wave);
    FIELD("Wave.frameCount", struct Wave, .frameCount, 1);
    FIELD("Wave.sampleRate", struct Wave, .sampleRate, 1);
    FIELD("Wave.sampleSize", struct Wave, .sampleSize, 1);
    FIELD("Wave.channels", struct Wave, .channels, 1);
    RECORD("AudioStream", struct AudioStream);
    FIELD("AudioStream.sampleRate", struct AudioStream, .sampleRate, 1);
    FIELD("AudioStream.sampleSize", struct AudioStream, .sampleSize, 1);
    FIELD("AudioStream.channels", struct AudioStream, .channels, 1);
    RECORD("Sound", struct Sound);
    FIELD("Sound.stream", struct Sound, .stream.sampleRate, 1);
    FIELD("Sound.frameCount", struct Sound, .frameCount, 1);
    RECORD("Music", struct Music);
    FIELD("Music.stream", struct Music, .stream.sampleRate, 1);
    FIELD("Music.frameCount", struct Music, .frameCount, 1);
    FIELD("Music.looping", struct Music, .looping, 1);
    FIELD("Music.ctxType", struct Music, .ctxType, 1);
    RECORD("VrDeviceInfo", struct VrDeviceInfo);
    FIELD("VrDeviceInfo.hResolution", struct VrDeviceInfo, .hResolution, 1);
    FIELD("VrDeviceInfo.vResolution", struct VrDeviceInfo, .vResolution, 1);
    FIELD("VrDeviceInfo.hScreenSize", struct VrDeviceInfo, .hScreenSize, 1);
    FIELD("VrDeviceInfo.vScreenSize", struct VrDeviceInfo, .vScreenSize, 1);
    FIELD("VrDeviceInfo.eyeToScreenDistance", struct VrDeviceInfo,
          .eyeToScreenDistance, 1);
    FIELD("VrDeviceInfo.lensSeparationDistance", struct VrDeviceInfo,
          .lensSeparationDistance, 1);
    FIELD("VrDeviceInfo.interpupillaryDistance", struct VrDeviceInfo,
          .interpupillaryDistance, 1);
    FIELD("VrDeviceInfo.lensDistortionValues", struct VrDeviceInfo,
          .lensDistortionValues[0], 1);
    FIELD("VrDeviceInfo.chromaAbCorrection", struct VrDeviceInfo,
          .chromaAbCorrection[0], 1);
    RECORD("VrStereoConfig", struct VrStereoConfig);
    FIELD("VrStereoConfig.projection", struct VrStereoConfig,
          .projection[0].m0, 1);
    FIELD("VrStereoConfig.viewOffset", struct VrStereoConfig,
          .viewOffset[0].m0, 1);
    FIELD("VrStereoConfig.leftLensCenter", struct VrStereoConfig,
          .leftLensCenter[0], 1);
    FIELD("VrStereoConfig.rightLensCenter", struct VrStereoConfig,
          .rightLensCenter[0], 1);
    FIELD("VrStereoConfig.leftScreenCenter", struct VrStereoConfig,
          .leftScreenCenter[0], 1);
    FIELD("VrStereoConfig.rightScreenCenter", struct VrStereoConfig,
          .rightScreenCenter[0], 1);
    FIELD("VrStereoConfig.scale", struct VrStereoConfig, .scale[0], 1);
    FIELD("VrStereoConfig.scaleIn", struct VrStereoConfig, .scaleIn[0], 1);
    RECORD("FilePathList", struct FilePathList);
    FIELD("FilePathList.count", struct FilePathList, .count, 1);
    RECORD("AutomationEvent", struct AutomationEvent);
    FIELD("AutomationEvent.frame", struct AutomationEvent, .frame, 1);
    FIELD("AutomationEvent.type", struct AutomationEvent, .type, 1);
    FIELD("AutomationEvent.params", struct AutomationEvent, .params[0], 1);
    RECORD("AutomationEventList", struct AutomationEventList);
    FIELD("AutomationEventList.capacity", struct AutomationEventList,
          .capacity, 1);
    FIELD("AutomationEventList.count", struct AutomationEventList, .count, 1);
    RECORD("rlVertexBuffer", struct rlVertexBuffer);
    FIELD("rlVertexBuffer.elementCount", struct rlVertexBuffer, .elementCount,
          1);
    FIELD("rlVertexBuffer.vaoId", struct rlVertexBuffer, .vaoId, 1);
    FIELD("rlVertexBuffer.vboId", struct rlVertexBuffer, .vboId[0], 1);
    RECORD("rlDrawCall", struct rlDrawCall);
    FIELD("rlDrawCall.mode", struct rlDrawCall, .mode, 1);
    FIELD("rlDrawCall.vertexCount", struct rlDrawCall, .vertexCount, 1);
    FIELD("rlDrawCall.vertexAlignment", struct rlDrawCall, .vertexAlignment, 1);
    FIELD("rlDrawCall.textureId", struct rlDrawCall, .textureId, 1);
    RECORD("rlRenderBatch", struct rlRenderBatch);
    FIELD("rlRenderBatch.bufferCount", struct rlRenderBatch, .bufferCount, 1);
    FIELD("rlRenderBatch.currentBuffer", struct rlRenderBatch, .currentBuffer,
          1);
    FIELD("rlRenderBatch.drawCounter", struct rlRenderBatch, .drawCounter, 1);
    FIELD("rlRenderBatch.currentDepth", struct rlRenderBatch, .currentDepth, 1);
    RECORD("float3", struct float3);
    FIELD("float3.v", struct float3, .v[0], 1);
    RECORD("float16", struct float16);
    FIELD("float16.v", struct float16, .v[0], 1);
    return 0;
}
