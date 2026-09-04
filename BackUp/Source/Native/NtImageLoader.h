#ifndef NATIVE_NT_RUNTIME_CLEAN_NT_IMAGE_LOADER_H
#define NATIVE_NT_RUNTIME_CLEAN_NT_IMAGE_LOADER_H



#include <cstddef>
#include <cstdint>


namespace NtLoader
{
    struct LoadedNtImage
    {
        void* ImageBase;
        std::size_t SizeOfImage;
        std::uintptr_t OriginalImageBase;
        std::uintptr_t RuntimeImageBase;
    };

    bool LoadCleanNtdllImage(void* RuntimeNtdllBase, LoadedNtImage* Image);

    void UnloadCleanNtdllImage(LoadedNtImage* Image);

    void* GetCleanExportRoutineAddressByHash(const LoadedNtImage& Image, uint32_t FunNameHash);

  
}

#endif