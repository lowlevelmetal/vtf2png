#include <iostream>
#include <string>
#include <filesystem>

#include "vtf.hpp"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace fs = std::filesystem;

void printUsage(const char* programName) {
    std::cout << "Usage: " << programName << " <input.vtf> [output.png]" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  -h, --help     Show this help message" << std::endl;
    std::cout << "  -i, --info     Show VTF file information only" << std::endl;
    std::cout << "  -f, --frame N  Extract frame N (default: 0)" << std::endl;
    std::cout << "  -m, --mip N    Extract mip level N (default: 0, highest resolution)" << std::endl;
    std::cout << std::endl;
    std::cout << "If output filename is not specified, it will be derived from input filename." << std::endl;
}

void printVTFInfo(const vtf::VTFFile& file) {
    const auto& header = file.getHeader();
    
    std::cout << "VTF Information:" << std::endl;
    std::cout << "  Version: " << header.version[0] << "." << header.version[1] << std::endl;
    std::cout << "  Size: " << header.width << "x" << header.height << std::endl;
    std::cout << "  Frames: " << header.frames << std::endl;
    std::cout << "  Mip levels: " << static_cast<int>(header.mipmapCount) << std::endl;
    std::cout << "  Format: " << vtf::formatToString(header.highResImageFormat) << std::endl;
    std::cout << "  Flags: 0x" << std::hex << header.flags << std::dec << std::endl;
    
    if (header.version[1] >= 2) {
        std::cout << "  Depth: " << header.depth << std::endl;
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::string inputFile;
    std::string outputFile;
    bool showInfo = false;
    uint16_t frame = 0;
    uint8_t mipLevel = 0;
    
    // Parse arguments
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "-i" || arg == "--info") {
            showInfo = true;
        } else if (arg == "-f" || arg == "--frame") {
            if (i + 1 < argc) {
                frame = static_cast<uint16_t>(std::stoi(argv[++i]));
            } else {
                std::cerr << "Error: --frame requires a number" << std::endl;
                return 1;
            }
        } else if (arg == "-m" || arg == "--mip") {
            if (i + 1 < argc) {
                mipLevel = static_cast<uint8_t>(std::stoi(argv[++i]));
            } else {
                std::cerr << "Error: --mip requires a number" << std::endl;
                return 1;
            }
        } else if (inputFile.empty()) {
            inputFile = arg;
        } else if (outputFile.empty()) {
            outputFile = arg;
        }
    }
    
    if (inputFile.empty()) {
        std::cerr << "Error: No input file specified" << std::endl;
        printUsage(argv[0]);
        return 1;
    }
    
    // Load VTF file
    vtf::VTFFile vtfFile;
    if (!vtfFile.load(inputFile)) {
        std::cerr << "Error: Failed to load VTF file: " << inputFile << std::endl;
        return 1;
    }
    
    // Show info if requested
    if (showInfo) {
        printVTFInfo(vtfFile);
        if (outputFile.empty()) {
            return 0;
        }
    }
    
    // Generate output filename if not specified
    if (outputFile.empty()) {
        fs::path inputPath(inputFile);
        outputFile = inputPath.stem().string() + ".png";
    }
    
    // Validate frame and mip level
    if (frame >= vtfFile.getFrameCount()) {
        std::cerr << "Error: Invalid frame " << frame << " (max: " << vtfFile.getFrameCount() - 1 << ")" << std::endl;
        return 1;
    }
    
    if (mipLevel >= vtfFile.getMipmapCount()) {
        std::cerr << "Error: Invalid mip level " << static_cast<int>(mipLevel) 
                  << " (max: " << static_cast<int>(vtfFile.getMipmapCount() - 1) << ")" << std::endl;
        return 1;
    }
    
    // Extract image
    std::cout << "Converting: " << inputFile << " -> " << outputFile << std::endl;
    std::cout << "  Frame: " << frame << ", Mip level: " << static_cast<int>(mipLevel) << std::endl;
    
    vtf::Image image = vtfFile.getImage(frame, mipLevel);
    
    if (image.data.empty()) {
        std::cerr << "Error: Failed to decode image" << std::endl;
        return 1;
    }
    
    std::cout << "  Output size: " << image.width << "x" << image.height << std::endl;
    
    // Write PNG
    int result = stbi_write_png(
        outputFile.c_str(),
        static_cast<int>(image.width),
        static_cast<int>(image.height),
        4, // RGBA
        image.data.data(),
        static_cast<int>(image.width * 4)
    );
    
    if (result == 0) {
        std::cerr << "Error: Failed to write PNG file: " << outputFile << std::endl;
        return 1;
    }
    
    std::cout << "Successfully converted!" << std::endl;
    
    return 0;
}
