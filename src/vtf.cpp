#include "vtf.hpp"
#include "dxt.hpp"
#include <fstream>
#include <cstring>
#include <algorithm>
#include <iostream>

namespace vtf {

const char* formatToString(ImageFormat format) {
    switch (format) {
        case ImageFormat::NONE: return "NONE";
        case ImageFormat::RGBA8888: return "RGBA8888";
        case ImageFormat::ABGR8888: return "ABGR8888";
        case ImageFormat::RGB888: return "RGB888";
        case ImageFormat::BGR888: return "BGR888";
        case ImageFormat::RGB565: return "RGB565";
        case ImageFormat::I8: return "I8";
        case ImageFormat::IA88: return "IA88";
        case ImageFormat::P8: return "P8";
        case ImageFormat::A8: return "A8";
        case ImageFormat::RGB888_BLUESCREEN: return "RGB888_BLUESCREEN";
        case ImageFormat::BGR888_BLUESCREEN: return "BGR888_BLUESCREEN";
        case ImageFormat::ARGB8888: return "ARGB8888";
        case ImageFormat::BGRA8888: return "BGRA8888";
        case ImageFormat::DXT1: return "DXT1";
        case ImageFormat::DXT3: return "DXT3";
        case ImageFormat::DXT5: return "DXT5";
        case ImageFormat::BGRX8888: return "BGRX8888";
        case ImageFormat::BGR565: return "BGR565";
        case ImageFormat::BGRX5551: return "BGRX5551";
        case ImageFormat::BGRA4444: return "BGRA4444";
        case ImageFormat::DXT1_ONEBITALPHA: return "DXT1_ONEBITALPHA";
        case ImageFormat::BGRA5551: return "BGRA5551";
        case ImageFormat::UV88: return "UV88";
        case ImageFormat::UVWQ8888: return "UVWQ8888";
        case ImageFormat::RGBA16161616F: return "RGBA16161616F";
        case ImageFormat::RGBA16161616: return "RGBA16161616";
        case ImageFormat::UVLX8888: return "UVLX8888";
        default: return "UNKNOWN";
    }
}

bool VTFFile::load(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return false;
    }
    
    size_t fileSize = static_cast<size_t>(file.tellg());
    file.seekg(0, std::ios::beg);
    
    m_rawData.resize(fileSize);
    if (!file.read(reinterpret_cast<char*>(m_rawData.data()), fileSize)) {
        std::cerr << "Failed to read file: " << filename << std::endl;
        return false;
    }
    
    return loadFromMemory(m_rawData.data(), m_rawData.size());
}

bool VTFFile::loadFromMemory(const uint8_t* data, size_t size) {
    if (size < sizeof(VTFHeader)) {
        std::cerr << "File too small to be a valid VTF" << std::endl;
        return false;
    }
    
    // Copy header
    std::memcpy(&m_header, data, sizeof(VTFHeader));
    
    // Verify signature
    if (std::memcmp(m_header.signature, "VTF\0", 4) != 0) {
        std::cerr << "Invalid VTF signature" << std::endl;
        return false;
    }
    
    // Check version (support 7.0 to 7.5)
    if (m_header.version[0] != 7 || m_header.version[1] > 5) {
        std::cerr << "Unsupported VTF version: " << m_header.version[0] << "." << m_header.version[1] << std::endl;
        return false;
    }
    
    // Store data offset (header size)
    m_dataOffset = m_header.headerSize;
    
    // Handle older versions that may not have all header fields
    if (m_header.version[1] < 2) {
        m_header.depth = 1;
    }
    
    // Keep raw data reference
    m_rawData.assign(data, data + size);
    
    return true;
}

size_t VTFFile::calculateImageSize(ImageFormat format, uint32_t width, uint32_t height) const {
    // Ensure minimum size of 1x1
    width = std::max(width, 1u);
    height = std::max(height, 1u);
    
    switch (format) {
        case ImageFormat::RGBA8888:
        case ImageFormat::ABGR8888:
        case ImageFormat::ARGB8888:
        case ImageFormat::BGRA8888:
        case ImageFormat::BGRX8888:
        case ImageFormat::UVWQ8888:
        case ImageFormat::UVLX8888:
            return width * height * 4;
            
        case ImageFormat::RGB888:
        case ImageFormat::BGR888:
        case ImageFormat::RGB888_BLUESCREEN:
        case ImageFormat::BGR888_BLUESCREEN:
            return width * height * 3;
            
        case ImageFormat::RGB565:
        case ImageFormat::BGR565:
        case ImageFormat::BGRX5551:
        case ImageFormat::BGRA5551:
        case ImageFormat::BGRA4444:
        case ImageFormat::IA88:
        case ImageFormat::UV88:
            return width * height * 2;
            
        case ImageFormat::I8:
        case ImageFormat::P8:
        case ImageFormat::A8:
            return width * height;
            
        case ImageFormat::DXT1:
        case ImageFormat::DXT1_ONEBITALPHA:
            return ((width + 3) / 4) * ((height + 3) / 4) * 8;
            
        case ImageFormat::DXT3:
        case ImageFormat::DXT5:
            return ((width + 3) / 4) * ((height + 3) / 4) * 16;
            
        case ImageFormat::RGBA16161616:
        case ImageFormat::RGBA16161616F:
            return width * height * 8;
            
        default:
            return 0;
    }
}

size_t VTFFile::calculateMipmapOffset(uint16_t frame, uint8_t mipLevel) const {
    // VTF stores mipmaps from smallest to largest
    // We need to skip: low-res thumbnail + smaller mipmaps + previous frames
    
    size_t offset = m_dataOffset;
    
    // Skip low-resolution thumbnail if present
    if (m_header.lowResImageFormat != ImageFormat::NONE) {
        offset += calculateImageSize(m_header.lowResImageFormat, 
                                     m_header.lowResImageWidth, 
                                     m_header.lowResImageHeight);
    }
    
    // Calculate sizes for all mip levels
    uint32_t depth = std::max(static_cast<uint32_t>(1), static_cast<uint32_t>(m_header.depth));
    
    // Skip mipmaps (stored smallest first)
    for (int mip = m_header.mipmapCount - 1; mip > mipLevel; --mip) {
        uint32_t mipWidth = std::max(static_cast<uint32_t>(m_header.width >> mip), 1u);
        uint32_t mipHeight = std::max(static_cast<uint32_t>(m_header.height >> mip), 1u);
        uint32_t mipDepth = std::max(depth >> mip, 1u);
        
        size_t mipSize = calculateImageSize(m_header.highResImageFormat, mipWidth, mipHeight);
        offset += mipSize * mipDepth * m_header.frames;
    }
    
    // Skip previous frames at this mip level
    uint32_t mipWidth = std::max(static_cast<uint32_t>(m_header.width >> mipLevel), 1u);
    uint32_t mipHeight = std::max(static_cast<uint32_t>(m_header.height >> mipLevel), 1u);
    uint32_t mipDepth = std::max(depth >> mipLevel, 1u);
    
    size_t frameSize = calculateImageSize(m_header.highResImageFormat, mipWidth, mipHeight) * mipDepth;
    offset += frameSize * frame;
    
    return offset;
}

void VTFFile::decodeImage(const uint8_t* src, uint8_t* dst, uint32_t width, uint32_t height, ImageFormat format) const {
    size_t pixelCount = static_cast<size_t>(width) * height;
    
    switch (format) {
        case ImageFormat::RGBA8888:
            std::memcpy(dst, src, pixelCount * 4);
            break;
            
        case ImageFormat::ABGR8888:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 4 + 3]; // R
                dst[i * 4 + 1] = src[i * 4 + 2]; // G
                dst[i * 4 + 2] = src[i * 4 + 1]; // B
                dst[i * 4 + 3] = src[i * 4 + 0]; // A
            }
            break;
            
        case ImageFormat::ARGB8888:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 4 + 1]; // R
                dst[i * 4 + 1] = src[i * 4 + 2]; // G
                dst[i * 4 + 2] = src[i * 4 + 3]; // B
                dst[i * 4 + 3] = src[i * 4 + 0]; // A
            }
            break;
            
        case ImageFormat::BGRA8888:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 4 + 2]; // R
                dst[i * 4 + 1] = src[i * 4 + 1]; // G
                dst[i * 4 + 2] = src[i * 4 + 0]; // B
                dst[i * 4 + 3] = src[i * 4 + 3]; // A
            }
            break;
            
        case ImageFormat::BGRX8888:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 4 + 2]; // R
                dst[i * 4 + 1] = src[i * 4 + 1]; // G
                dst[i * 4 + 2] = src[i * 4 + 0]; // B
                dst[i * 4 + 3] = 255;            // A (opaque)
            }
            break;
            
        case ImageFormat::RGB888:
        case ImageFormat::RGB888_BLUESCREEN:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 3 + 0]; // R
                dst[i * 4 + 1] = src[i * 3 + 1]; // G
                dst[i * 4 + 2] = src[i * 3 + 2]; // B
                dst[i * 4 + 3] = 255;            // A
            }
            break;
            
        case ImageFormat::BGR888:
        case ImageFormat::BGR888_BLUESCREEN:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 3 + 2]; // R
                dst[i * 4 + 1] = src[i * 3 + 1]; // G
                dst[i * 4 + 2] = src[i * 3 + 0]; // B
                dst[i * 4 + 3] = 255;            // A
            }
            break;
            
        case ImageFormat::RGB565: {
            for (size_t i = 0; i < pixelCount; ++i) {
                uint16_t pixel = static_cast<uint16_t>(src[i * 2]) | 
                                (static_cast<uint16_t>(src[i * 2 + 1]) << 8);
                dst[i * 4 + 0] = static_cast<uint8_t>(((pixel >> 11) & 0x1F) * 255 / 31);
                dst[i * 4 + 1] = static_cast<uint8_t>(((pixel >> 5) & 0x3F) * 255 / 63);
                dst[i * 4 + 2] = static_cast<uint8_t>((pixel & 0x1F) * 255 / 31);
                dst[i * 4 + 3] = 255;
            }
            break;
        }
            
        case ImageFormat::BGR565: {
            for (size_t i = 0; i < pixelCount; ++i) {
                uint16_t pixel = static_cast<uint16_t>(src[i * 2]) | 
                                (static_cast<uint16_t>(src[i * 2 + 1]) << 8);
                dst[i * 4 + 2] = static_cast<uint8_t>(((pixel >> 11) & 0x1F) * 255 / 31);
                dst[i * 4 + 1] = static_cast<uint8_t>(((pixel >> 5) & 0x3F) * 255 / 63);
                dst[i * 4 + 0] = static_cast<uint8_t>((pixel & 0x1F) * 255 / 31);
                dst[i * 4 + 3] = 255;
            }
            break;
        }
            
        case ImageFormat::BGRA4444: {
            for (size_t i = 0; i < pixelCount; ++i) {
                uint16_t pixel = static_cast<uint16_t>(src[i * 2]) | 
                                (static_cast<uint16_t>(src[i * 2 + 1]) << 8);
                dst[i * 4 + 2] = static_cast<uint8_t>(((pixel >> 0) & 0x0F) * 255 / 15);
                dst[i * 4 + 1] = static_cast<uint8_t>(((pixel >> 4) & 0x0F) * 255 / 15);
                dst[i * 4 + 0] = static_cast<uint8_t>(((pixel >> 8) & 0x0F) * 255 / 15);
                dst[i * 4 + 3] = static_cast<uint8_t>(((pixel >> 12) & 0x0F) * 255 / 15);
            }
            break;
        }
            
        case ImageFormat::BGRA5551: {
            for (size_t i = 0; i < pixelCount; ++i) {
                uint16_t pixel = static_cast<uint16_t>(src[i * 2]) | 
                                (static_cast<uint16_t>(src[i * 2 + 1]) << 8);
                dst[i * 4 + 2] = static_cast<uint8_t>(((pixel >> 0) & 0x1F) * 255 / 31);
                dst[i * 4 + 1] = static_cast<uint8_t>(((pixel >> 5) & 0x1F) * 255 / 31);
                dst[i * 4 + 0] = static_cast<uint8_t>(((pixel >> 10) & 0x1F) * 255 / 31);
                dst[i * 4 + 3] = (pixel & 0x8000) ? 255 : 0;
            }
            break;
        }
            
        case ImageFormat::I8:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i];
                dst[i * 4 + 1] = src[i];
                dst[i * 4 + 2] = src[i];
                dst[i * 4 + 3] = 255;
            }
            break;
            
        case ImageFormat::IA88:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 2];
                dst[i * 4 + 1] = src[i * 2];
                dst[i * 4 + 2] = src[i * 2];
                dst[i * 4 + 3] = src[i * 2 + 1];
            }
            break;
            
        case ImageFormat::A8:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = 255;
                dst[i * 4 + 1] = 255;
                dst[i * 4 + 2] = 255;
                dst[i * 4 + 3] = src[i];
            }
            break;
            
        case ImageFormat::UV88:
            for (size_t i = 0; i < pixelCount; ++i) {
                dst[i * 4 + 0] = src[i * 2 + 0];
                dst[i * 4 + 1] = src[i * 2 + 1];
                dst[i * 4 + 2] = 128;
                dst[i * 4 + 3] = 255;
            }
            break;
            
        case ImageFormat::DXT1:
            dxt::decodeDXT1(src, dst, width, height, false);
            break;
            
        case ImageFormat::DXT1_ONEBITALPHA:
            dxt::decodeDXT1(src, dst, width, height, true);
            break;
            
        case ImageFormat::DXT3:
            dxt::decodeDXT3(src, dst, width, height);
            break;
            
        case ImageFormat::DXT5:
            dxt::decodeDXT5(src, dst, width, height);
            break;
            
        default:
            std::cerr << "Unsupported image format: " << formatToString(format) << std::endl;
            std::memset(dst, 0, pixelCount * 4);
            break;
    }
}

Image VTFFile::getImage(uint16_t frame, uint8_t mipLevel) const {
    Image result;
    
    if (frame >= m_header.frames) {
        std::cerr << "Invalid frame: " << frame << " (max: " << m_header.frames - 1 << ")" << std::endl;
        return result;
    }
    
    if (mipLevel >= m_header.mipmapCount) {
        std::cerr << "Invalid mip level: " << static_cast<int>(mipLevel) 
                  << " (max: " << static_cast<int>(m_header.mipmapCount - 1) << ")" << std::endl;
        return result;
    }
    
    result.width = std::max(static_cast<uint32_t>(m_header.width >> mipLevel), 1u);
    result.height = std::max(static_cast<uint32_t>(m_header.height >> mipLevel), 1u);
    result.data.resize(static_cast<size_t>(result.width) * result.height * 4);
    
    size_t offset = calculateMipmapOffset(frame, mipLevel);
    
    if (offset >= m_rawData.size()) {
        std::cerr << "Invalid data offset" << std::endl;
        return result;
    }
    
    decodeImage(m_rawData.data() + offset, result.data.data(), result.width, result.height, m_header.highResImageFormat);
    
    return result;
}

} // namespace vtf
