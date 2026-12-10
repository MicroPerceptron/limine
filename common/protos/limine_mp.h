#ifndef PROTOS__LIMINE_MP_H__
#define PROTOS__LIMINE_MP_H__

#include <stdint.h>

#ifndef LIMINE_H
#error "include <limine.h> before <protos/limine_mp.h>"
#endif

#define LIMINE_MP_FRAMEBUFFER_SOURCE_REQUEST_ID \
    { LIMINE_COMMON_MAGIC, 0x28143af3420a1fff, 0xd1f11b7ac1c98b44 }

#define LIMINE_MP_FRAMEBUFFER_SOURCE_UNKNOWN 0
#define LIMINE_MP_FRAMEBUFFER_SOURCE_PCI 1

// Revision-1 probe-mask bits: which source proofs ran and how far each got,
// per framebuffer.  Values mirror the FB_PROBE_* constants in common/lib/fb.h
// (the loader-side recorder); EXTENSIONS.md is the contract.
#define LIMINE_MP_FRAMEBUFFER_PROBE_DP_PRESENT     (1 << 0)
#define LIMINE_MP_FRAMEBUFFER_PROBE_DP_PCI_PREFIX  (1 << 1)
#define LIMINE_MP_FRAMEBUFFER_PROBE_DP_LOCATED     (1 << 2)
#define LIMINE_MP_FRAMEBUFFER_PROBE_CHILD_SCAN     (1 << 3)
#define LIMINE_MP_FRAMEBUFFER_PROBE_CHILD_RELATION (1 << 4)
#define LIMINE_MP_FRAMEBUFFER_PROBE_CONSOLE_HANDLE (1 << 5)
#define LIMINE_MP_FRAMEBUFFER_PROBE_CONOUT_VAR     (1 << 6)
#define LIMINE_MP_FRAMEBUFFER_PROBE_CONOUT_PCI     (1 << 7)
#define LIMINE_MP_FRAMEBUFFER_PROBE_CONOUT_UNIQUE  (1 << 8)
#define LIMINE_MP_FRAMEBUFFER_PROBE_SOURCE_PCI     (1 << 9)
#define LIMINE_MP_FRAMEBUFFER_PROBE_HANDLES_SHIFT  16
#define LIMINE_MP_FRAMEBUFFER_PROBE_INDEX_SHIFT    24

struct limine_mp_framebuffer_pci_source {
    uint64_t segment;
    uint64_t bus;
    uint64_t device;
    uint64_t function;
};

struct limine_mp_framebuffer_source {
    uint64_t type;
    LIMINE_PTR(void *) data;
};

struct limine_mp_framebuffer_source_response {
    uint64_t revision;
    uint64_t entry_count;
    LIMINE_PTR(struct limine_mp_framebuffer_source **) entries;
    // Revision >= 1: `entry_count` probe masks, index-aligned with `entries`.
    // Readers must gate on `revision` before touching this field.
    LIMINE_PTR(uint64_t *) probe_masks;
};

struct limine_mp_framebuffer_source_request {
    uint64_t id[4];
    uint64_t revision;
    LIMINE_PTR(struct limine_mp_framebuffer_source_response *) response;
};

// Firmware variables: a snapshot of executable-named UEFI variables, read
// with GetVariable before ExitBootServices.  EXTENSIONS.md is the contract.
#define LIMINE_MP_FIRMWARE_VARIABLES_REQUEST_ID \
    { LIMINE_COMMON_MAGIC, 0xdfe064a6fea8d4bc, 0xf8ada720be67dbf6 }

// Request bounds.  A request outside them is answered with no response.
#define LIMINE_MP_FIRMWARE_VARIABLES_MAX_NAMES 64
#define LIMINE_MP_FIRMWARE_VARIABLE_NAME_SIZE  64

// Snapshot bounds.  A variable past them is recorded as TOO_LARGE.
#define LIMINE_MP_FIRMWARE_VARIABLE_MAX_DATA      0x10000
#define LIMINE_MP_FIRMWARE_VARIABLES_MAX_SNAPSHOT 0x40000

// Snapshot blob layout (little-endian, position-independent).
#define LIMINE_MP_FIRMWARE_VARIABLES_MAGIC       0x5646504dU // "MPFV"
#define LIMINE_MP_FIRMWARE_VARIABLES_FORMAT      1
#define LIMINE_MP_FIRMWARE_VARIABLES_HEADER_SIZE 16
#define LIMINE_MP_FIRMWARE_VARIABLE_RECORD_SIZE  40

#define LIMINE_MP_FIRMWARE_VARIABLE_PRESENT    0
#define LIMINE_MP_FIRMWARE_VARIABLE_TOO_LARGE  1
#define LIMINE_MP_FIRMWARE_VARIABLE_READ_ERROR 2

// `efi_status` bit 31 carries the EFI error bit; bits [30:0] the code.
#define LIMINE_MP_FIRMWARE_VARIABLE_EFI_ERROR (1U << 31)

struct limine_mp_firmware_variable_name {
    // EFI_GUID in its in-memory layout (Data1..3 little-endian).
    uint8_t vendor_guid[16];
    // NUL-terminated printable ASCII, at most NAME_SIZE - 1 characters.
    char name[LIMINE_MP_FIRMWARE_VARIABLE_NAME_SIZE];
};

struct limine_mp_firmware_variables_header {
    uint32_t magic;
    uint16_t format;
    uint16_t header_size;
    uint32_t record_count;
    uint32_t used_size;
};

struct limine_mp_firmware_variable_record {
    uint8_t vendor_guid[16];
    uint32_t attributes;
    uint32_t data_size;
    uint32_t reported_size;
    uint32_t efi_status;
    uint32_t record_size;
    uint16_t status;
    uint8_t name_len;
    uint8_t reserved;
    // Followed by `name_len` name bytes (no NUL), then `data_size` data
    // bytes, then zero padding to `record_size` (a multiple of 8).
};

struct limine_mp_firmware_variables_response {
    uint64_t revision;
    uint64_t snapshot_size;
    LIMINE_PTR(void *) snapshot;
};

struct limine_mp_firmware_variables_request {
    uint64_t id[4];
    uint64_t revision;
    LIMINE_PTR(struct limine_mp_firmware_variables_response *) response;
    uint64_t name_count;
    LIMINE_PTR(const struct limine_mp_firmware_variable_name *) names;
};

#endif
