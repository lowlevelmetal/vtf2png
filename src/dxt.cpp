#include "dxt.hpp"
#include <algorithm>
#include <cstring>

namespace dxt {

namespace {

// Unpack RGB565 color to RGB888
inline void unpackRGB565(uint16_t color, uint8_t& r, uint8_t& g, uint8_t& b) {
    r = static_cast<uint8_t>(((color >> 11) & 0x1F) * 255 / 31);
    g = static_cast<uint8_t>(((color >> 5) & 0x3F) * 255 / 63);
    b = static_cast<uint8_t>((color & 0x1F) * 255 / 31);
}

// Read 16-bit little-endian value
inline uint16_t readLE16(const uint8_t* data) {
    return static_cast<uint16_t>(data[0]) | (static_cast<uint16_t>(data[1]) << 8);
}

// Read 32-bit little-endian value
inline uint32_t readLE32(const uint8_t* data) {
    return static_cast<uint32_t>(data[0]) |
           (static_cast<uint32_t>(data[1]) << 8) |
           (static_cast<uint32_t>(data[2]) << 16) |
           (static_cast<uint32_t>(data[3]) << 24);
}

} // anonymous namespace

void decodeDXT1Block(const uint8_t* src, uint8_t* dst, int dstPitch, bool hasAlpha) {
    uint16_t c0 = readLE16(src);
    uint16_t c1 = readLE16(src + 2);
    uint32_t bits = readLE32(src + 4);
    
    uint8_t colors[4][4]; // 4 colors, each with RGBA
    
    // Decode color endpoints
    unpackRGB565(c0, colors[0][0], colors[0][1], colors[0][2]);
    colors[0][3] = 255;
    
    unpackRGB565(c1, colors[1][0], colors[1][1], colors[1][2]);
    colors[1][3] = 255;
    
    // Interpolate other colors
    if (c0 > c1 || !hasAlpha) {
        // 4-color block
        colors[2][0] = static_cast<uint8_t>((2 * colors[0][0] + colors[1][0]) / 3);
        colors[2][1] = static_cast<uint8_t>((2 * colors[0][1] + colors[1][1]) / 3);
        colors[2][2] = static_cast<uint8_t>((2 * colors[0][2] + colors[1][2]) / 3);
        colors[2][3] = 255;
        
        colors[3][0] = static_cast<uint8_t>((colors[0][0] + 2 * colors[1][0]) / 3);
        colors[3][1] = static_cast<uint8_t>((colors[0][1] + 2 * colors[1][1]) / 3);
        colors[3][2] = static_cast<uint8_t>((colors[0][2] + 2 * colors[1][2]) / 3);
        colors[3][3] = 255;
    } else {
        // 3-color block with transparency
        colors[2][0] = static_cast<uint8_t>((colors[0][0] + colors[1][0]) / 2);
        colors[2][1] = static_cast<uint8_t>((colors[0][1] + colors[1][1]) / 2);
        colors[2][2] = static_cast<uint8_t>((colors[0][2] + colors[1][2]) / 2);
        colors[2][3] = 255;
        
        colors[3][0] = 0;
        colors[3][1] = 0;
        colors[3][2] = 0;
        colors[3][3] = 0; // Transparent
    }
    
    // Write 4x4 block
    for (int y = 0; y < 4; ++y) {
        uint8_t* row = dst + y * dstPitch;
        for (int x = 0; x < 4; ++x) {
            int idx = (bits >> (2 * (4 * y + x))) & 0x03;
            row[x * 4 + 0] = colors[idx][0];
            row[x * 4 + 1] = colors[idx][1];
            row[x * 4 + 2] = colors[idx][2];
            row[x * 4 + 3] = colors[idx][3];
        }
    }
}

void decodeDXT3Block(const uint8_t* src, uint8_t* dst, int dstPitch) {
    // First 8 bytes are explicit alpha values (4 bits per pixel)
    const uint8_t* alphaData = src;
    
    // Decode color block (same as DXT1 but without transparency mode)
    decodeDXT1Block(src + 8, dst, dstPitch, false);
    
    // Apply alpha values
    for (int y = 0; y < 4; ++y) {
        uint16_t alphaRow = readLE16(alphaData + y * 2);
        uint8_t* row = dst + y * dstPitch;
        for (int x = 0; x < 4; ++x) {
            uint8_t alpha4 = (alphaRow >> (x * 4)) & 0x0F;
            row[x * 4 + 3] = static_cast<uint8_t>(alpha4 * 255 / 15);
        }
    }
}

void decodeDXT5Block(const uint8_t* src, uint8_t* dst, int dstPitch) {
    // First 8 bytes are interpolated alpha
    uint8_t alpha0 = src[0];
    uint8_t alpha1 = src[1];
    
    // 48-bit alpha indices (3 bits per pixel)
    uint64_t alphaBits = 0;
    for (int i = 0; i < 6; ++i) {
        alphaBits |= static_cast<uint64_t>(src[2 + i]) << (8 * i);
    }
    
    // Calculate alpha palette
    uint8_t alphas[8];
    alphas[0] = alpha0;
    alphas[1] = alpha1;
    
    if (alpha0 > alpha1) {
        // 8-alpha block
        for (int i = 2; i < 8; ++i) {
            alphas[i] = static_cast<uint8_t>(((8 - i) * alpha0 + (i - 1) * alpha1) / 7);
        }
    } else {
        // 6-alpha block
        for (int i = 2; i < 6; ++i) {
            alphas[i] = static_cast<uint8_t>(((6 - i) * alpha0 + (i - 1) * alpha1) / 5);
        }
        alphas[6] = 0;
        alphas[7] = 255;
    }
    
    // Decode color block
    decodeDXT1Block(src + 8, dst, dstPitch, false);
    
    // Apply interpolated alpha
    for (int y = 0; y < 4; ++y) {
        uint8_t* row = dst + y * dstPitch;
        for (int x = 0; x < 4; ++x) {
            int pixelIdx = y * 4 + x;
            int alphaIdx = static_cast<int>((alphaBits >> (3 * pixelIdx)) & 0x07);
            row[x * 4 + 3] = alphas[alphaIdx];
        }
    }
}

void decodeDXT1(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height, bool hasAlpha) {
    uint32_t blocksX = (width + 3) / 4;
    uint32_t blocksY = (height + 3) / 4;
    
    for (uint32_t by = 0; by < blocksY; ++by) {
        for (uint32_t bx = 0; bx < blocksX; ++bx) {
            uint8_t block[4 * 4 * 4]; // 4x4 RGBA
            decodeDXT1Block(src, block, 16, hasAlpha);
            src += 8;
            
            // Copy block to output, handling edge cases
            for (int y = 0; y < 4 && by * 4 + y < height; ++y) {
                for (int x = 0; x < 4 && bx * 4 + x < width; ++x) {
                    uint32_t dstIdx = ((by * 4 + y) * width + (bx * 4 + x)) * 4;
                    std::memcpy(dst + dstIdx, block + (y * 4 + x) * 4, 4);
                }
            }
        }
    }
}

void decodeDXT3(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height) {
    uint32_t blocksX = (width + 3) / 4;
    uint32_t blocksY = (height + 3) / 4;
    
    for (uint32_t by = 0; by < blocksY; ++by) {
        for (uint32_t bx = 0; bx < blocksX; ++bx) {
            uint8_t block[4 * 4 * 4];
            decodeDXT3Block(src, block, 16);
            src += 16;
            
            for (int y = 0; y < 4 && by * 4 + y < height; ++y) {
                for (int x = 0; x < 4 && bx * 4 + x < width; ++x) {
                    uint32_t dstIdx = ((by * 4 + y) * width + (bx * 4 + x)) * 4;
                    std::memcpy(dst + dstIdx, block + (y * 4 + x) * 4, 4);
                }
            }
        }
    }
}

void decodeDXT5(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height) {
    uint32_t blocksX = (width + 3) / 4;
    uint32_t blocksY = (height + 3) / 4;
    
    for (uint32_t by = 0; by < blocksY; ++by) {
        for (uint32_t bx = 0; bx < blocksX; ++bx) {
            uint8_t block[4 * 4 * 4];
            decodeDXT5Block(src, block, 16);
            src += 16;
            
            for (int y = 0; y < 4 && by * 4 + y < height; ++y) {
                for (int x = 0; x < 4 && bx * 4 + x < width; ++x) {
                    uint32_t dstIdx = ((by * 4 + y) * width + (bx * 4 + x)) * 4;
                    std::memcpy(dst + dstIdx, block + (y * 4 + x) * 4, 4);
                }
            }
        }
    }
}

} // namespace dxt
