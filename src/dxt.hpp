#pragma once

#include <cstdint>

namespace dxt {

// Decode a 4x4 block of DXT1 compressed data
void decodeDXT1Block(const uint8_t* src, uint8_t* dst, int dstPitch, bool hasAlpha = false);

// Decode a 4x4 block of DXT3 compressed data
void decodeDXT3Block(const uint8_t* src, uint8_t* dst, int dstPitch);

// Decode a 4x4 block of DXT5 compressed data
void decodeDXT5Block(const uint8_t* src, uint8_t* dst, int dstPitch);

// Decode full DXT1 image
void decodeDXT1(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height, bool hasAlpha = false);

// Decode full DXT3 image
void decodeDXT3(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height);

// Decode full DXT5 image
void decodeDXT5(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height);

} // namespace dxt
