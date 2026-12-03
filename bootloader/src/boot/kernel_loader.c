#include <boot/kernel_loader.h>

#include <elf/elf_loader.h>
#include <uefi/efi_file.h>
#include <uefi/protocols/efi_loaded_image.h>
#include <uefi/protocols/efi_simple_file_system.h>

/* EFI_LOADED_IMAGE_PROTOCOL GUID. */
static EFI_GUID LoadedImageProtocolGuid = {
    0x5B1B31A1, 0x9562, 0x11D2,
    {0x8E, 0x3F, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};

/* EFI_SIMPLE_FILE_SYSTEM_PROTOCOL GUID. */
static EFI_GUID SimpleFileSystemProtocolGuid = {
    0x964E5B22, 0x6459, 0x11D2,
    {0x8E, 0x39, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}
};

EFI_STATUS KernelLoadFromBootDevice(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    UINT64 *KernelEntryPoint
)
{
    if (SystemTable == NULL || SystemTable->BootServices == NULL ||
        KernelEntryPoint == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    *KernelEntryPoint = 0;

    EFI_STATUS Status;
    EFI_LOADED_IMAGE_PROTOCOL *LoadedImage = NULL;
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *FileSystem = NULL;
    EFI_FILE_PROTOCOL *Root = NULL;
    EFI_FILE_PROTOCOL *KernelFile = NULL;
    VOID *KernelBuffer = NULL;
    UINT64 KernelFileSize = 0;

    Status = SystemTable->BootServices->HandleProtocol(
        ImageHandle,
        &LoadedImageProtocolGuid,
        (VOID **)&LoadedImage
    );
    if (Status != EFI_SUCCESS) return Status;
    if (LoadedImage == NULL || LoadedImage->DeviceHandle == NULL)
        return EFI_LOAD_ERROR;

    Status = SystemTable->BootServices->HandleProtocol(
        LoadedImage->DeviceHandle,
        &SimpleFileSystemProtocolGuid,
        (VOID **)&FileSystem
    );
    if (Status != EFI_SUCCESS) return Status;
    if (FileSystem == NULL || FileSystem->OpenVolume == NULL)
        return EFI_UNSUPPORTED;

    Status = FileSystem->OpenVolume(FileSystem, &Root);
    if (Status != EFI_SUCCESS) return Status;
    if (Root == NULL || Root->Open == NULL) {
        if (Root != NULL && Root->Close != NULL) Root->Close(Root);
        return EFI_UNSUPPORTED;
    }

    Status = Root->Open(
        Root,
        &KernelFile,
        L"\\boot\\kernel.elf",
        EFI_FILE_MODE_READ,
        0
    );
    if (Status != EFI_SUCCESS) {
        Root->Close(Root);
        return Status;
    }

    if (KernelFile == NULL || KernelFile->SetPosition == NULL ||
        KernelFile->GetPosition == NULL || KernelFile->Read == NULL) {
        Status = EFI_UNSUPPORTED;
        goto Cleanup;
    }

    Status = KernelFile->SetPosition(KernelFile, 0xFFFFFFFFFFFFFFFFULL);
    if (Status != EFI_SUCCESS) goto Cleanup;

    Status = KernelFile->GetPosition(KernelFile, &KernelFileSize);
    if (Status != EFI_SUCCESS) goto Cleanup;

    Status = KernelFile->SetPosition(KernelFile, 0);
    if (Status != EFI_SUCCESS) goto Cleanup;

    if (KernelFileSize == 0 || KernelFileSize > (UINT64)(UINTN)-1) {
        Status = EFI_LOAD_ERROR;
        goto Cleanup;
    }

    Status = SystemTable->BootServices->AllocatePool(
        EfiLoaderData,
        (UINTN)KernelFileSize,
        &KernelBuffer
    );
    if (Status != EFI_SUCCESS) goto Cleanup;

    UINTN TotalRead = 0;
    while (TotalRead < (UINTN)KernelFileSize) {
        UINTN BytesToRead = (UINTN)KernelFileSize - TotalRead;
        Status = KernelFile->Read(
            KernelFile,
            &BytesToRead,
            (UINT8 *)KernelBuffer + TotalRead
        );
        if (Status != EFI_SUCCESS) goto Cleanup;
        if (BytesToRead == 0) {
            Status = EFI_LOAD_ERROR;
            goto Cleanup;
        }
        TotalRead += BytesToRead;
    }

    Status = LoadKernel(
        SystemTable,
        KernelBuffer,
        TotalRead,
        KernelEntryPoint
    );

    /* KernelBuffer is intentionally retained: its pool allocation is
       harmless at handoff and avoids freeing memory that the ELF loader
       might have referenced while constructing the image. */

Cleanup:
    if (KernelFile != NULL && KernelFile->Close != NULL)
        KernelFile->Close(KernelFile);
    if (Root != NULL && Root->Close != NULL)
        Root->Close(Root);

    return Status;
}
