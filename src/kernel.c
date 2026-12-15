#include <stdint.h>
#include "font8x8_basic.h"
#define UART0      ((volatile unsigned char *)0x10000000)
#define FW_CFG_DMA ((volatile uint64_t *)0x10100010)
#define SCREEN     ((volatile uint32_t *)0x81000000)
int kbdfound = 0;
uint64_t kbd_port = 0;
//structs for keyboard
struct kbd_event {
    uint16_t type;
    uint16_t code;
    uint32_t value;
} __attribute__((packed));

struct desc_entry {
    uint64_t addr;
    uint32_t len;
    uint16_t flags;
    uint16_t next;
} __attribute__((packed));

struct avail_ring {
    uint16_t flags;
    uint16_t idx;
    uint16_t ring[16];
} __attribute__((packed));

struct used_ring {
    uint16_t flags;
    uint16_t idx;
    struct { uint32_t id; uint32_t len; } ring[16];
} __attribute__((packed)) __attribute__((aligned(4096)));

struct kbd_event  events[16];
struct desc_entry desc[16];
struct avail_ring avail;
struct used_ring  used;

static inline uint16_t swap16(uint16_t x) {
    return (x << 8) | (x >> 8);
}

static inline uint32_t swap32(uint32_t x) {
    return ((x & 0x000000FFU) << 24) |
        ((x & 0x0000FF00U) << 8) |
        ((x & 0x00FF0000U) >> 8) |
        ((x & 0xFF000000U) >> 24);
}

static inline uint64_t swap64(uint64_t x) {
    return ((uint64_t)swap32((uint32_t)x) << 32) | swap32((uint32_t)(x >> 32));
}

void puts(const char* s) {
    while (*s) {
        if (*s == '\n') *UART0 = '\r';
        *UART0 = *s++;
    }
}

int streq(const char* a, const char* b) {
    while (*a && *b && *a == *b) { a++; b++; }
    return *a == *b;
}

volatile struct {
    uint32_t ctrl, len;
    uint64_t addr;
} __attribute__((packed)) dma;

void fw_cfg_dma(uint32_t ctrl, uint32_t len, void* addr) {
    dma.ctrl = swap32(ctrl);
    dma.len = swap32(len);
    dma.addr = swap64((uint64_t)addr);
    *FW_CFG_DMA = swap64((uint64_t)&dma);
    while (swap32(dma.ctrl) & ~1U) {}
}

struct {
    uint64_t addr;
    uint32_t fourcc, flags, width, height, stride;
} __attribute__((packed)) screen_cfg;

void put_pixel(int x, int y, uint32_t color) {
    if (x < 0 || x >= 800 || y < 0 || y >= 600) return;
    SCREEN[y * 800 + x] = color;
}
void put_hex(uint64_t value) {
    const char* hex_chars = "0123456789ABCDEF";
	puts("0x");
    for (int i = 60; i >= 0; i -= 4) {
        uint8_t nibble = (value >> i) & 0xF;
        *UART0 = hex_chars[nibble];
    }
}

void draw_rect(int x, int y, int w, int h, uint32_t color) {
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            put_pixel(x + i, y + j, color);
        }
    }
}
//letter
void draw_char(int x, int y, char c, uint32_t color) {
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            /* If this dot in the 8x8 grid is turned ON, light up the pixel */
            if (font8x8_basic[(unsigned char)c][row] & (1 << col)) {
                put_pixel(x + col, y + row, color);
            }
        }
    }
}
//letters
void draw_string(int x, int y, const char* str, uint32_t color) {
    while (*str != '\0') {
        draw_char(x, y, *str, color);
        x += 8;   /* Move 8 pixels right for the next letter */
        str++;
    }
}
void kmain(void) {
    //this
    puts("Searching for etc/ramfb...\n");

    /* 1. Read number of fw_cfg files (selector 0x0019 = FW_CFG_FILE_DIR) */
    uint32_t count = 0;
    fw_cfg_dma((0x0019U << 16) | 0x0A, sizeof(count), &count);
    count = swap32(count);

    /* 2. Loop through files to find "etc/ramfb" and grab its real selector ID */
    struct {
        uint32_t size;
        uint16_t select;
        uint16_t reserved;
        char name[56];
    } __attribute__((packed)) entry;
    
    for (uint32_t i = 0; i < count; i++) {
        fw_cfg_dma(0x02, sizeof(entry), &entry);
        if (streq(entry.name, "etc/ramfb")) {
            uint16_t sel = swap16(entry.select);

            screen_cfg.addr = swap64(0x81000000);
            screen_cfg.fourcc = swap32(0x34325258); /* 'XR24' */
            screen_cfg.flags = 0;
            screen_cfg.width = swap32(800);
            screen_cfg.height = swap32(600);
            screen_cfg.stride = swap32(800 * 4);

            /* Write screen_cfg into ramfb's exact selector */
            fw_cfg_dma(((uint32_t)sel << 16) | 0x18, sizeof(screen_cfg), &screen_cfg);
			puts("Found etc/ramfb and configured it!\n");
            break;
        }
    }
    //to this was AI
    for (int y = 0; y < 600; y++) {
        for (int x = 0; x < 800; x++) {
            SCREEN[y * 800 + x] = 0x001E3A8A;
        }
    }
	//rect
	draw_rect(30, 50, 15, 5, 0x00FFFFFF);
    draw_string(50, 50, "HELLO WORLD", 0x00FFFFFF);
    //find the keyboard
    for (int i = 0; i < 8; i++) {
        uint64_t port = 0x10001000 + (i * 0x1000);//loop through the ports
        volatile uint32_t* id_register = (volatile uint32_t*)(port + 0x08);
		uint32_t id = *id_register;
        if (id == 18) {
            puts("Keyboard found!\n");
            puts("Keyboard port: ");
			put_hex(port);
            puts("\n");
			kbdfound = 1;
            //setup mode
            *(volatile uint32_t*)(port + 0x070) = 0;
            *(volatile uint32_t*)(port + 0x070) = 1;
            *(volatile uint32_t*)(port + 0x070) = 1 | 2;
            *(volatile uint32_t*)(port + 0x070) = 1 | 2 | 8;
            volatile uint32_t* startupkbd = (volatile uint32_t*)(port + 0x070);
            uint32_t id = *startupkbd;
            put_hex(id);
            //setup
            for (int j = 0; j < 16; j++) {
                desc[j].addr = (uint64_t)&events[j];
                desc[j].len = 8;
                desc[j].flags = 2;
                desc[j].next = 0;
                avail.ring[j] = j;
			}
            avail.idx = 16;
            *(volatile uint32_t*)(port + 0x030) = 0;
            *(volatile uint32_t*)(port + 0x038) = 16;
            //hand addresses
            uint64_t d = (uint64_t)&desc;
            uint64_t a = (uint64_t)&avail;
            uint64_t u = (uint64_t)&used;

            *(volatile uint32_t*)(port + 0x080) = (uint32_t)d;
            *(volatile uint32_t*)(port + 0x084) = (uint32_t)(d >> 32);

            *(volatile uint32_t*)(port + 0x090) = (uint32_t)a;
            *(volatile uint32_t*)(port + 0x094) = (uint32_t)(a >> 32);

            *(volatile uint32_t*)(port + 0x0A0) = (uint32_t)u;
            *(volatile uint32_t*)(port + 0x0A4) = (uint32_t)(u >> 32);
			//enable the keyboard
            *(volatile uint32_t*)(port + 0x044) = 1;
            *(volatile uint32_t*)(port + 0x070) = 1 | 2 | 8 | 4;
            *(volatile uint32_t*)(port + 0x050) = 0;
            puts("Version: "); put_hex(*(volatile uint32_t*)(port + 0x004)); puts("\n");
            puts("Status:  "); put_hex(*(volatile uint32_t*)(port + 0x070)); puts("\n");
            puts("QReady:  "); put_hex(*(volatile uint32_t*)(port + 0x044)); puts("\n");

        }
    }
    if (!kbdfound) {
        puts("Keyboard not found!\n");
	}
    uint16_t last_seen = 0;
    while (1) {
        __asm__ volatile ("fence iorw, iorw" ::: "memory");

        if (last_seen != used.idx) {
            uint16_t slot = used.ring[last_seen % 16].id;

            if (events[slot].type == 1 && events[slot].value == 1) {
                puts("Key code: ");
                put_hex(events[slot].code);
                puts("\n");
            }//AI
            /* 1. Put the sticky note slot back into the "Empty" tray */
            avail.ring[avail.idx % 16] = slot;

            /* 2. Make sure memory is updated before incrementing avail.idx */
            __asm__ volatile ("fence iorw, iorw" ::: "memory");
            avail.idx++;
            for (int i = 0; i < 8; i++) {
                uint64_t port = 0x10001000 + (i * 0x1000);//loop through the ports
                volatile uint32_t* id_register = (volatile uint32_t*)(port + 0x08);
                uint32_t id = *id_register;
                if (id == 18) {
                    kbd_port = port;
                }
            }
            /* 3. Ring the doorbell so QEMU knows a fresh sticky note is ready */
            *(volatile uint32_t*)(kbd_port + 0x050) = 0;

            last_seen++;
        }
    }
}

