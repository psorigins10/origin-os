#include <boot/exit_boot_services.h>

#define MEMORY_MAP_EXTRA_DESCRIPTORS 16
#define MEMORY_MAP_MAX_ATTEMPTS      8
#define EFI_PAGE_SIZE                4096

EFI_STATUS ExitBootServicesAndGetMemoryMap(
    EFI_HANDLE ImageHandle,
    EFI_SYSTEM_TABLE *SystemTable,
    EFI_MEMORY_DESCRIPTOR **MemoryMap,
    UINTN *MemoryMapSize,
    UINTN *DescriptorSize
)
{
    if (SystemTable == NULL || SystemTable->BootServices == NULL ||
        MemoryMap == NULL || MemoryMapSize == NULL || DescriptorSize == NULL) {
        return EFI_INVALID_PARAMETER;
    }

    *MemoryMap = NULL;
    *MemoryMapSize = 0;
    *DescriptorSize = 0;

    EFI_BOOT_SERVICES *BS = SystemTable->BootServices;
    UINTN Capacity = 0;
    EFI_MEMORY_DESCRIPTOR *Buffer = NULL;

    /* First query the required size. This call is expected to return
       EFI_BUFFER_TOO_SMALL and also supplies the descriptor size. */
    UINTN RequiredSize = 0;
    UINTN MapKey = 0;
    UINTN LocalDescriptorSize = 0;
    UINT32 DescriptorVersion = 0;

    EFI_STATUS Status = BS->GetMemoryMap(
        &RequiredSize,
        NULL,
        &MapKey,
        &LocalDescriptorSize,
        &DescriptorVersion
    );

    if (Status != EFI_BUFFER_TOO_SMALL || LocalDescriptorSize == 0)
        return (Status == EFI_SUCCESS) ? EFI_LOAD_ERROR : Status;

    Capacity = RequiredSize +
        MEMORY_MAP_EXTRA_DESCRIPTORS * LocalDescriptorSize;

    Status = BS->AllocatePool(EfiLoaderData, Capacity, (VOID **)&Buffer);
    if (Status != EFI_SUCCESS) return Status;

    for (UINTN Attempt = 0; Attempt < MEMORY_MAP_MAX_ATTEMPTS; ++Attempt) {
        UINTN ActualSize = Capacity;

        Status = BS->GetMemoryMap(
            &ActualSize,
            Buffer,
            &MapKey,
            &LocalDescriptorSize,
            &DescriptorVersion
        );

        if (Status == EFI_BUFFER_TOO_SMALL) {
            /* Grow the buffer before retrying. This allocation changes the
               map, which is fine because the next loop obtains a fresh key. */
            UINTN NewCapacity = ActualSize +
                MEMORY_MAP_EXTRA_DESCRIPTORS * LocalDescriptorSize;
            EFI_MEMORY_DESCRIPTOR *NewBuffer = NULL;
            Status = BS->AllocatePool(
                EfiLoaderData,
                NewCapacity,
                (VOID **)&NewBuffer
            );
            if (Status != EFI_SUCCESS) return Status;
            Buffer = NewBuffer;
            Capacity = NewCapacity;
            continue;
        }

        if (Status != EFI_SUCCESS) return Status;

        /* CRITICAL: no Boot Service calls between these two calls. */
        Status = BS->ExitBootServices(ImageHandle, MapKey);
        if (Status == EFI_SUCCESS) {
            *MemoryMap = Buffer;
            *MemoryMapSize = ActualSize;
            *DescriptorSize = LocalDescriptorSize;
            return EFI_SUCCESS;
        }

        if (Status != EFI_INVALID_PARAMETER)
            return Status;

        /* The map key became stale. Loop and request a fresh map. */
    }

    return EFI_LOAD_ERROR;
}
