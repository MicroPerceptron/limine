# MicroPerceptron Limine extensions

This fork implements optional Limine protocol features used by MicroPerceptron
systems. Unsupported bootloaders leave each extension request's response
untouched, as they do for any other unknown Limine request.

## Framebuffer source

The framebuffer source feature identifies the firmware device that produced
each entry in the standard Limine framebuffer response.

```c
#define LIMINE_MP_FRAMEBUFFER_SOURCE_REQUEST_ID \
    { LIMINE_COMMON_MAGIC, 0x28143af3420a1fff, 0xd1f11b7ac1c98b44 }

#define LIMINE_MP_FRAMEBUFFER_SOURCE_UNKNOWN 0
#define LIMINE_MP_FRAMEBUFFER_SOURCE_PCI 1

struct limine_mp_framebuffer_pci_source {
    uint64_t segment;
    uint64_t bus;
    uint64_t device;
    uint64_t function;
};

struct limine_mp_framebuffer_source {
    uint64_t type;
    void *data;
};

struct limine_mp_framebuffer_source_response {
    uint64_t revision;
    uint64_t entry_count;
    struct limine_mp_framebuffer_source **entries;
    // Revision >= 1 only.
    uint64_t *probe_masks;
};

struct limine_mp_framebuffer_source_request {
    uint64_t id[4];
    uint64_t revision;
    struct limine_mp_framebuffer_source_response *response;
};
```

The request requires the standard Limine framebuffer request. The response is
omitted when that request is absent or has no framebuffers. `entry_count` equals
the standard response's `framebuffer_count`, and entries correspond by index.

For `LIMINE_MP_FRAMEBUFFER_SOURCE_UNKNOWN`, `data` is `NULL`. For
`LIMINE_MP_FRAMEBUFFER_SOURCE_PCI`, `data` points to a
`limine_mp_framebuffer_pci_source`. Segment, bus, device, and function use PCI
segment-group numbering. Values outside the PCI ranges are never reported as a
PCI source.

UEFI GOP handles are first resolved through their device paths to the closest
handle supporting `EFI_PCI_IO_PROTOCOL`. If firmware installs GOP on a child
whose device path cannot be resolved to PCI I/O, the loader accepts only an
explicit `EFI_OPEN_PROTOCOL_BY_CHILD_CONTROLLER` relationship naming that GOP
handle. When both relations are absent and the GOP handle is exactly the
system table's `ConsoleOutHandle` — the console-splitter posture, where the
aggregate handle carries no device path and no recorded PCI parent — the
loader resolves the firmware's own `ConOut` variable: every instance of that
multi-instance device path that reaches an `EFI_PCI_IO_PROTOCOL` handle must
agree on one PCI function, which is then the console framebuffer's source.
The selected PCI I/O protocol's `GetLocation()` method provides the PCI
coordinates in every proof. Failure of all three positive relationships, a
non-PCI provider, a `ConOut` naming two PCI devices, and BIOS VBE all produce
an unknown source rather than an inferred identity.

### Revision 1: probe masks

A revision >= 1 response adds `probe_masks`: `entry_count` `uint64_t` values,
index-aligned with `entries`, recording how far each source proof advanced
for that framebuffer. A serial-less machine can then name the exact firmware
shape that defeated attribution from the mask alone.

```c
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
```

Bits `[23:16]` carry the number of GOP handles the loader enumerated and bits
`[31:24]` this framebuffer's handle index, both saturating at `0xff`; BIOS VBE
framebuffers report a zero mask. Bit meanings are fixed for revision 1;
future proof steps append bits rather than renumbering.

## Firmware variables

The firmware variables feature snapshots UEFI variables the executable names,
read with `GetVariable` while boot services are still up. It exists for
platform data that firmware publishes only as variables (for example, OEM
radio power limits) to an executable with no EFI runtime services of its own.
The loader holds no policy: it reads exactly the names in the request, within
fixed bounds, and nothing else.

```c
#define LIMINE_MP_FIRMWARE_VARIABLES_REQUEST_ID \
    { LIMINE_COMMON_MAGIC, 0xdfe064a6fea8d4bc, 0xf8ada720be67dbf6 }

#define LIMINE_MP_FIRMWARE_VARIABLES_MAX_NAMES 64
#define LIMINE_MP_FIRMWARE_VARIABLE_NAME_SIZE  64
#define LIMINE_MP_FIRMWARE_VARIABLE_MAX_DATA      0x10000
#define LIMINE_MP_FIRMWARE_VARIABLES_MAX_SNAPSHOT 0x40000

struct limine_mp_firmware_variable_name {
    uint8_t vendor_guid[16];  // EFI_GUID in memory layout
    char name[64];            // NUL-terminated printable ASCII
};

struct limine_mp_firmware_variables_response {
    uint64_t revision;
    uint64_t snapshot_size;
    void *snapshot;
};

struct limine_mp_firmware_variables_request {
    uint64_t id[4];
    uint64_t revision;
    struct limine_mp_firmware_variables_response *response;
    uint64_t name_count;
    const struct limine_mp_firmware_variable_name *names;
};
```

The request is revision 0. `names` points to `name_count` entries inside the
executable image, `1 <= name_count <= 64`. Each `name` is printable ASCII
(`0x20..0x7e`), 1 to 63 characters, NUL-terminated within its 64-byte field;
the loader widens it to UCS-2 for `GetVariable`. A request that breaks any of
these rules, or whose array is outside the image, gets no response. The
feature exists only on UEFI; elsewhere the response stays null.

`snapshot` points to `snapshot_size` bytes. They are page-aligned, a whole
number of pages, typed bootloader-reclaimable, and shared with no other loader
structure. The data cap bounds only record data, so `snapshot_size` is at most
`MAX_SNAPSHOT` plus 64 data-less records of at most 104 bytes each, rounded up
to a page (270336 bytes). The bytes are position-independent and
little-endian:

```c
struct limine_mp_firmware_variables_header {   // 16 bytes
    uint32_t magic;          // 0x5646504d, "MPFV"
    uint16_t format;         // 1
    uint16_t header_size;    // 16
    uint32_t record_count;
    uint32_t used_size;      // header plus records; <= snapshot_size
};

struct limine_mp_firmware_variable_record {    // 40 bytes, 8-aligned
    uint8_t vendor_guid[16];
    uint32_t attributes;     // as GetVariable reported them
    uint32_t data_size;      // data bytes stored in this record
    uint32_t reported_size;  // the size firmware reported
    uint32_t efi_status;     // bit 31: EFI error bit; bits [30:0]: code
    uint32_t record_size;    // multiple of 8; skip distance to the next
    uint16_t status;
    uint8_t name_len;
    uint8_t reserved;        // 0
    // name_len name bytes (ASCII, no NUL), data_size data bytes, zero pad.
};

#define LIMINE_MP_FIRMWARE_VARIABLE_PRESENT    0
#define LIMINE_MP_FIRMWARE_VARIABLE_TOO_LARGE  1
#define LIMINE_MP_FIRMWARE_VARIABLE_READ_ERROR 2
```

Records follow the header in request order. A variable `GetVariable` reports
as `EFI_NOT_FOUND` has no record. Every other named variable has exactly one:

- `PRESENT`: the data follows the name. `data_size` may be smaller than
  `reported_size` only if the variable shrank between the sizing read and the
  data read.
- `TOO_LARGE`: firmware reported more than `MAX_DATA` (64 KiB), or the
  variable would have pushed the data past `MAX_SNAPSHOT` (256 KiB) in total.
  No data is stored; `reported_size` is what firmware asked for.
- `READ_ERROR`: either `GetVariable` call failed with anything other than
  `EFI_NOT_FOUND`. No data is stored; `efi_status` names the failure.

So a consumer can tell a variable that is absent from one the loader could
not deliver, and a refused variable is never mistaken for an absent one.
`attributes` is copied through unchanged; the loader does not judge whether a
variable is trustworthy, which is the consumer's platform policy (for example,
whether the firmware locked the variable's GUID).
