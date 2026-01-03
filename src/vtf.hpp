#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <memory>

namespace vtf {

// VTF image formats
enum class ImageFormat : int32_t {
    NONE = -1,
    RGBA8888 = 0,
    ABGR8888 = 1,
    RGB888 = 2,
    BGR888 = 3,
    RGB565 = 4,
    I8 = 5,
    IA88 = 6,
    P8 = 7,
    A8 = 8,
    RGB888_BLUESCREEN = 9,
    BGR888_BLUESCREEN = 10,
    ARGB8888 = 11,
    BGRA8888 = 12,
    DXT1 = 13,
    DXT3 = 14,
    DXT5 = 15,
    BGRX8888 = 16,
    BGR565 = 17,
    BGRX5551 = 18,
    BGRA4444 = 19,
    DXT1_ONEBITALPHA = 20,
    BGRA5551 = 21,
    UV88 = 22,
    UVWQ8888 = 23,
    RGBA16161616F = 24,
    RGBA16161616 = 25,
    UVLX8888 = 26
};

// VTF file header (version 7.0-7.5)
#pragma pack(push, 1)
struct VTFHeader {
    char signature[4];          // "VTF\0"
    uint32_t version[2];        // version[0].version[1]
    uint32_t headerSize;
    uint16_t width;
    uint16_t height;
    uint32_t flags;
    uint16_t frames;
    uint16_t firstFrame;
    uint8_t padding0[4];
    float reflectivity[3];
    uint8_t padding1[4];
    float bumpScale;
    ImageFormat highResImageFormat;
    uint8_t mipmapCount;
    ImageFormat lowResImageFormat;
    uint8_t lowResImageWidth;
    uint8_t lowResImageHeight;
    
    // Version 7.2+
    uint16_t depth;
    
    // Version 7.3+
    uint8_t padding2[3];
    uint32_t numResources;
};
#pragma pack(pop)

struct Image {
    uint32_t width;
    uint32_t height;
    std::vector<uint8_t> data;  // RGBA format
};

class VTFFile {
public:
    VTFFile() = default;
    ~VTFFile() = default;
    
    bool load(const std::string& filename);
    bool loadFromMemory(const uint8_t* data, size_t size);
    
    uint32_t getWidth() const { return m_header.width; }
    uint32_t getHeight() const { return m_header.height; }
    uint16_t getFrameCount() const { return m_header.frames; }
    uint8_t getMipmapCount() const { return m_header.mipmapCount; }
    ImageFormat getFormat() const { return m_header.highResImageFormat; }
    
    // Get the largest mipmap of a specific frame as RGBA
    Image getImage(uint16_t frame = 0, uint8_t mipLevel = 0) const;
    
    const VTFHeader& getHeader() const { return m_header; }
    
private:
    VTFHeader m_header{};
    std::vector<uint8_t> m_rawData;
    size_t m_dataOffset = 0;
    
    size_t calculateImageSize(ImageFormat format, uint32_t width, uint32_t height) const;
    size_t calculateMipmapOffset(uint16_t frame, uint8_t mipLevel) const;
    void decodeImage(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height, ImageFormat format) const;
};

const char* formatToString(ImageFormat format);

} // namespace vtf
