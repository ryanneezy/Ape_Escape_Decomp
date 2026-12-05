#ifndef SPU_TYPES_H
#define SPU_TYPES_H

#include <stdint.h>

#define SPU_RAM_SIZE    (512 * 1024)    /* 512 KB */
#define SPU_NUM_VOICES  24
#define SPU_SAMPLE_RATE 44100

/* ADPCM block: 16 bytes = 28 samples. */
#define ADPCM_BLOCK_SIZE    16
#define ADPCM_SAMPLES_PER_BLOCK 28

/* ADSR phases. */
typedef enum {
    ADSR_ATTACK = 0,
    ADSR_DECAY,
    ADSR_SUSTAIN,
    ADSR_RELEASE,
    ADSR_OFF
} AdsrPhase;

/* One SPU voice's internal state. */
typedef struct {
    /* Register shadow (written by the game). */
    int16_t  vol_l, vol_r;
    uint16_t pitch;         /* 0x1000 = 44.1 kHz */
    uint16_t addr;          /* sample start address / 8 */
    uint16_t adsr1, adsr2;
    uint16_t repeat_addr;   /* loop address / 8 */

    /* Runtime state. */
    int      active;        /* voice is sounding */
    int      key_on;        /* pending key-on */
    int      key_off;       /* pending key-off */
    int      noise_on;      /* noise generator instead of ADPCM */
    int      reverb_on;     /* send to reverb */

    /* ADPCM decoder state. */
    uint32_t cur_addr;      /* current byte offset in SPU RAM */
    int      block_pos;     /* sample index within current 28-sample block */
    int16_t  prev0, prev1;  /* ADPCM filter history */
    int16_t  samples[ADPCM_SAMPLES_PER_BLOCK]; /* decoded block */

    /* Interpolation. */
    uint32_t counter;       /* fractional sample position (12.12 fixed-point) */

    /* ADSR envelope. */
    AdsrPhase env_phase;
    int32_t  env_level;     /* current envelope level (0..0x7FFF) */
    int32_t  env_rate;      /* current rate counter */
} SpuVoice;

/* Full SPU state. */
typedef struct {
    uint8_t  ram[SPU_RAM_SIZE];
    SpuVoice voice[SPU_NUM_VOICES];

    /* Global registers. */
    int16_t  main_vol_l, main_vol_r;
    int16_t  reverb_vol_l, reverb_vol_r;
    int16_t  cd_vol_l, cd_vol_r;
    int16_t  ext_vol_l, ext_vol_r;

    uint32_t key_on;        /* 24-bit mask */
    uint32_t key_off;       /* 24-bit mask */
    uint32_t noise_on;      /* 24-bit mask */
    uint32_t reverb_on;     /* 24-bit mask */
    uint32_t endx;          /* 24-bit end flags */

    uint16_t ctrl;          /* SPUCNT */
    uint16_t stat;          /* SPUSTAT */
    uint16_t xfer_addr;     /* transfer address / 8 */
    uint16_t irq_addr;      /* IRQ address */
    uint16_t reverb_addr;   /* reverb work area start / 8 */

    /* DMA state. */
    uint32_t dma_madr;      /* source address in main RAM */
    uint32_t dma_bcr;       /* block count | words-per-block */
    uint32_t dma_chcr;      /* DMA control */
    int      dma_busy;

    /* Noise generator. */
    uint16_t noise_level;
    uint32_t noise_cnt;

    /* Output ring buffer. */
    int16_t  *out_buf;      /* interleaved L/R samples */
    uint32_t  out_size;     /* total samples (L+R pairs) */
    uint32_t  out_write;    /* write cursor */
    uint32_t  out_read;     /* read cursor */
} SpuState;

#endif
