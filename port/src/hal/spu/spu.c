/* spu.c: PS1 SPU HLE — 24 ADPCM voices with ADSR, pitch, reverb-send, noise.
 *
 * The game writes directly to SPU registers memory-mapped at 0x1F801C00.
 * Each vblank we sync those registers, process key on/off, advance each
 * voice by (44100/50) samples, and mix into the output ring. */
#include "spu.h"
#include "native/psx_mem.h"
#include "native/perf_signpost.h"
#include <string.h>
#include <stdlib.h>
#include <stdatomic.h>

#define SAMPLES_PER_VBLANK (SPU_SAMPLE_RATE / 50) /* 882 for PAL */
#define OUT_RING_SIZE      (SAMPLES_PER_VBLANK * 8)

static SpuState spu;
static int16_t out_ring[OUT_RING_SIZE * 2]; /* L/R interleaved */
static _Atomic uint32_t out_write_atomic;
static _Atomic uint32_t out_read_atomic;

/* SPU I/O base in the arena. */
static volatile uint16_t *io_base(void) {
    return (volatile uint16_t *)psx_to_host(0x1F801C00);
}

/* DMA registers in the arena. */
static volatile uint32_t *dma_madr(void) { return (volatile uint32_t *)psx_to_host(0x1F8010C0); }
static volatile uint32_t *dma_bcr(void)  { return (volatile uint32_t *)psx_to_host(0x1F8010C4); }
static volatile uint32_t *dma_chcr(void) { return (volatile uint32_t *)psx_to_host(0x1F8010C8); }

/* ---- ADPCM decode ---- */

/* PS1 ADPCM filter coefficients (positive table from nocash docs). */
static const int32_t adpcm_pos[5] = { 0, 60, 115, 98, 122 };
static const int32_t adpcm_neg[5] = { 0,  0, -52, -55, -60 };

static void decode_adpcm_block(SpuVoice *v, const uint8_t *block) {
    uint8_t shift  = block[0] & 0x0F;
    uint8_t filter = (block[0] >> 4) & 0x07;
    if (filter > 4) filter = 4;
    if (shift > 12) shift = 9; /* hardware clamps to 9 for shifts > 12 */

    int32_t f_pos = adpcm_pos[filter];
    int32_t f_neg = adpcm_neg[filter];
    int32_t prev0 = v->prev0;
    int32_t prev1 = v->prev1;

    for (int i = 0; i < 28; i++) {
        int nibble;
        if (i % 2 == 0)
            nibble = (block[2 + i / 2]) & 0x0F;
        else
            nibble = (block[2 + i / 2] >> 4) & 0x0F;

        /* Sign-extend 4-bit nibble. */
        if (nibble >= 8) nibble -= 16;

        int32_t sample = (nibble << (12 - shift)) + ((prev0 * f_pos + prev1 * f_neg + 32) >> 6);

        /* Clamp to 16-bit. */
        if (sample > 32767) sample = 32767;
        if (sample < -32768) sample = -32768;

        v->samples[i] = (int16_t)sample;
        prev1 = prev0;
        prev0 = sample;
    }

    v->prev0 = (int16_t)prev0;
    v->prev1 = (int16_t)prev1;
}

/* ---- ADSR envelope ---- */

/* Rate tables from nocash PSX SPU docs. Simplified: use a step counter approach.
 * PS1 ADSR has complex non-linear rates; this is an approximation. */

/* PS1 ADSR: each rate 0..127 maps to a (step, shift) pair. The envelope
   counter ticks once every (1 << shift) samples; on each tick the envelope
   level changes by +/-step. We approximate this per-sample by returning
   step >> shift, clamped to at least +/-1 for non-zero rates. */
static int32_t adsr_rate_table(int rate, int dir) {
    if (rate == 0) return 0;
    /* nocash table: step = 7 - ((rate-1) % 4), shift = 11 - (rate-1)/4,
       clamped so shift >= 0. */
    int step = 7 - ((rate - 1) % 4);
    int shift = 11 - (rate - 1) / 4;
    int32_t val;
    if (shift < 0)
        val = step << (-shift);
    else
        val = step >> shift;
    if (val < 1) val = 1;
    return dir * val;
}

static void adsr_step(SpuVoice *v) {
    uint16_t a1 = v->adsr1;
    uint16_t a2 = v->adsr2;

    switch (v->env_phase) {
    case ADSR_ATTACK: {
        int rate = ((a1 >> 8) & 0x7F);
        int step = adsr_rate_table(rate, 1);
        int exp_mode = (a1 >> 15) & 1;
        if (exp_mode && v->env_level > 0x6000)
            step >>= 2;
        v->env_level += step;
        if (v->env_level >= 0x7FFF) {
            v->env_level = 0x7FFF;
            v->env_phase = ADSR_DECAY;
        }
        break;
    }
    case ADSR_DECAY: {
        int rate = ((a1 >> 4) & 0x0F) << 2;
        int step = adsr_rate_table(rate, -1);
        v->env_level += step;
        if (v->env_level < 0) v->env_level = 0;
        int sustain_level = ((a1 & 0x0F) + 1) << 11;
        if (v->env_level <= sustain_level)
            v->env_phase = ADSR_SUSTAIN;
        break;
    }
    case ADSR_SUSTAIN: {
        int rate = (a2 >> 6) & 0x7F;
        int dir = (a2 >> 14) & 1; /* 0 = increase, 1 = decrease */
        int step = adsr_rate_table(rate, dir ? -1 : 1);
        int exp_mode = (a2 >> 15) & 1;
        if (exp_mode) {
            if (dir && v->env_level < 0x1000) step >>= 2;
            if (!dir && v->env_level > 0x6000) step >>= 2;
        }
        v->env_level += step;
        if (v->env_level > 0x7FFF) v->env_level = 0x7FFF;
        if (v->env_level < 0) v->env_level = 0;
        break;
    }
    case ADSR_RELEASE: {
        int rate = (a2 & 0x1F) << 2;
        int exp_mode = (a2 >> 5) & 1;
        int step = adsr_rate_table(rate, -1);
        if (exp_mode && v->env_level < 0x1000)
            step >>= 2;
        v->env_level += step;
        if (v->env_level <= 0) {
            v->env_level = 0;
            v->env_phase = ADSR_OFF;
            v->active = 0;
        }
        break;
    }
    case ADSR_OFF:
        break;
    }
}

/* ---- Voice advance ---- */

/* PS1 noise generator: LFSR producing 16-bit noise. */
static int16_t noise_step(void) {
    uint16_t bit = ((spu.noise_level >> 15) ^ (spu.noise_level >> 12) ^
                     (spu.noise_level >> 11) ^ (spu.noise_level >> 10)) & 1;
    spu.noise_level = (spu.noise_level << 1) | bit;
    return (int16_t)spu.noise_level;
}

static int16_t voice_sample(SpuVoice *v, int voice_idx) {
    if (!v->active) return 0;

    int32_t sample;

    if (spu.noise_on & (1u << voice_idx)) {
        sample = (int32_t)spu.noise_level;
    } else {
        int idx = v->block_pos;
        int16_t s0 = v->samples[idx];
        int16_t s1 = (idx < 27) ? v->samples[idx + 1] : s0;
        int frac = (v->counter >> 4) & 0xFF;
        sample = s0 + ((s1 - s0) * frac >> 8);
    }

    sample = (sample * v->env_level) >> 15;

    return (int16_t)sample;
}

static void voice_advance(SpuVoice *v) {
    if (!v->active) return;

    /* Advance counter by pitch. */
    v->counter += v->pitch;

    /* Consume decoded samples. */
    while (v->counter >= 0x1000) {
        v->counter -= 0x1000;
        v->block_pos++;

        if (v->block_pos >= ADPCM_SAMPLES_PER_BLOCK) {
            v->block_pos = 0;

            uint8_t flags = spu.ram[(v->cur_addr + 1) & (SPU_RAM_SIZE - 1)];

            if (flags & 0x04) {
                v->repeat_addr = (uint16_t)(v->cur_addr / 8);
            }

            v->cur_addr = (v->cur_addr + ADPCM_BLOCK_SIZE) & (SPU_RAM_SIZE - 1);

            if (flags & 0x01) {
                spu.endx |= (1u << (v - spu.voice));
                if (flags & 0x02) {
                    v->cur_addr = (uint32_t)v->repeat_addr * 8;
                } else {
                    v->active = 0;
                    v->env_level = 0;
                    v->env_phase = ADSR_OFF;
                    return;
                }
            }

            decode_adpcm_block(v, &spu.ram[v->cur_addr & (SPU_RAM_SIZE - 1)]);
        }
    }

    adsr_step(v);
}

/* ---- Register sync ---- */

void spu_sync_regs(void) {
    volatile uint16_t *io = io_base();
    if (!io) return;

    /* Sync voice registers. */
    for (int i = 0; i < SPU_NUM_VOICES; i++) {
        SpuVoice *v = &spu.voice[i];
        int base = i * 8; /* 8 u16 registers per voice */
        v->vol_l  = (int16_t)io[base + 0];
        v->vol_r  = (int16_t)io[base + 1];
        v->pitch  = io[base + 2];
        v->addr   = io[base + 3];
        v->adsr1  = io[base + 4];
        v->adsr2  = io[base + 5];
        /* adsrVol (offset 6) is read-only from SPU side; we write it back. */
        io[base + 6] = (uint16_t)(v->env_level & 0x7FFF);
        /* repeatAddr (offset 7) is read-only from game side. */
    }

    /* Global registers (offsets from 0x1F801C00 in u16 units). */
    spu.main_vol_l   = (int16_t)io[0xC0]; /* 0x180/2 */
    spu.main_vol_r   = (int16_t)io[0xC1];
    spu.reverb_vol_l = (int16_t)io[0xC2];
    spu.reverb_vol_r = (int16_t)io[0xC3];

    uint32_t kon = io[0xC4] | ((uint32_t)io[0xC5] << 16);
    uint32_t koff = io[0xC6] | ((uint32_t)io[0xC7] << 16);

    spu.noise_on  = io[0xCA] | ((uint32_t)io[0xCB] << 16);
    spu.reverb_on = io[0xCC] | ((uint32_t)io[0xCD] << 16);

    /* Write back ENDX. */
    io[0xCE] = spu.endx & 0xFFFF;
    io[0xCF] = (spu.endx >> 16) & 0xFF;

    spu.reverb_addr = io[0xD1];
    spu.irq_addr    = io[0xD2];
    spu.xfer_addr   = io[0xD3];
    spu.ctrl        = io[0xD5];
    spu.stat        = io[0xD7];
    spu.cd_vol_l    = (int16_t)io[0xD8];
    spu.cd_vol_r    = (int16_t)io[0xD9];
    spu.ext_vol_l   = (int16_t)io[0xDA];
    spu.ext_vol_r   = (int16_t)io[0xDB];

    /* Process key on. */
    if (kon) {
        for (int i = 0; i < SPU_NUM_VOICES; i++) {
            if (kon & (1u << i)) {
                SpuVoice *v = &spu.voice[i];
                v->active = 1;
                v->env_phase = ADSR_ATTACK;
                v->env_level = 0;
                v->cur_addr = (uint32_t)v->addr * 8;
                v->block_pos = 0;
                v->counter = 0;
                v->prev0 = 0;
                v->prev1 = 0;
                decode_adpcm_block(v, &spu.ram[v->cur_addr & (SPU_RAM_SIZE - 1)]);
                spu.endx &= ~(1u << i);
            }
        }
        /* Clear KON after processing. */
        io[0xC4] = 0;
        io[0xC5] = 0;
    }

    /* Process key off. */
    if (koff) {
        for (int i = 0; i < SPU_NUM_VOICES; i++) {
            if (koff & (1u << i)) {
                spu.voice[i].env_phase = ADSR_RELEASE;
            }
        }
        io[0xC6] = 0;
        io[0xC7] = 0;
    }
}

/* ---- DMA ---- */

void spu_dma_transfer(void) {
    volatile uint32_t *madr = dma_madr();
    volatile uint32_t *bcr = dma_bcr();
    volatile uint32_t *chcr = dma_chcr();

    uint32_t control = *chcr;
    if (!(control & 0x01000000)) return; /* not started */

    uint32_t src_addr = *madr;
    uint32_t bc = *bcr;
    uint16_t words_per_block = bc & 0xFFFF;
    uint16_t num_blocks = (bc >> 16) & 0xFFFF;
    uint32_t total_bytes = (uint32_t)words_per_block * num_blocks * 4;

    uint32_t spu_offset = (uint32_t)spu.xfer_addr * 8;
    int to_spu = (control & 1) == 0;

    if (to_spu) {
        /* CPU -> SPU RAM. */
        const uint8_t *src = (const uint8_t *)psx_to_host(src_addr);
        if (src && total_bytes > 0) {
            for (uint32_t i = 0; i < total_bytes; i++) {
                spu.ram[(spu_offset + i) & (SPU_RAM_SIZE - 1)] = src[i];
            }
        }
    } else {
        /* SPU RAM -> CPU. */
        uint8_t *dst = (uint8_t *)psx_to_host(src_addr);
        if (dst && total_bytes > 0) {
            for (uint32_t i = 0; i < total_bytes; i++) {
                dst[i] = spu.ram[(spu_offset + i) & (SPU_RAM_SIZE - 1)];
            }
        }
    }

    /* Clear start bit, signal completion. */
    *chcr = control & ~0x01000000u;
    spu.dma_busy = 0;

    /* Fire the DMA callback via the event system. */
    extern void hal_deliver_event(uint32_t cls, uint32_t spec);
    hal_deliver_event(0xF0000009, 0x0004); /* HwSPU, EvSpCOMP */
}

/* ---- Mixing ---- */

/* PS1 main volume: if bit 15 is set, the value encodes a sweep command,
   not a fixed volume. Extract the fixed volume or use the last sweep level. */
static int16_t resolve_main_vol(int16_t raw) {
    if (!(raw & (int16_t)0x8000)) return raw;
    /* Sweep mode: use magnitude bits [14:0] as a reasonable approximation. */
    return (int16_t)(raw & 0x7FFF);
}

void spu_tick(void) {
    perf_signpost_begin(PERF_AUDIO_MIX);
    spu_sync_regs();

    if (*dma_chcr() & 0x01000000) {
        spu.xfer_addr = io_base()[0xD3];
        spu_dma_transfer();
    }

    int16_t mvl = resolve_main_vol(spu.main_vol_l);
    int16_t mvr = resolve_main_vol(spu.main_vol_r);

    uint32_t wr = atomic_load_explicit(&out_write_atomic, memory_order_relaxed);

    for (int s = 0; s < SAMPLES_PER_VBLANK; s++) {
        int32_t mix_l = 0, mix_r = 0;

        if (spu.noise_on) noise_step();

        for (int i = 0; i < SPU_NUM_VOICES; i++) {
            SpuVoice *v = &spu.voice[i];
            if (!v->active) continue;

            int16_t sample = voice_sample(v, i);
            voice_advance(v);

            int32_t sl = ((int32_t)sample * v->vol_l) >> 14;
            int32_t sr = ((int32_t)sample * v->vol_r) >> 14;

            mix_l += sl;
            mix_r += sr;
        }

        mix_l = (mix_l * mvl) >> 14;
        mix_r = (mix_r * mvr) >> 14;

        if (mix_l > 32767) mix_l = 32767;
        if (mix_l < -32768) mix_l = -32768;
        if (mix_r > 32767) mix_r = 32767;
        if (mix_r < -32768) mix_r = -32768;

        uint32_t wi = wr % OUT_RING_SIZE;
        out_ring[wi * 2 + 0] = (int16_t)mix_l;
        out_ring[wi * 2 + 1] = (int16_t)mix_r;
        wr++;
    }

    atomic_store_explicit(&out_write_atomic, wr, memory_order_release);
    perf_signpost_end(PERF_AUDIO_MIX);
}

uint32_t spu_read_output(int16_t *buf, uint32_t max_pairs) {
    uint32_t wr = atomic_load_explicit(&out_write_atomic, memory_order_acquire);
    uint32_t rd = atomic_load_explicit(&out_read_atomic, memory_order_relaxed);
    uint32_t avail = wr - rd;
    if (avail > max_pairs) avail = max_pairs;
    for (uint32_t i = 0; i < avail; i++) {
        uint32_t ri = (rd + i) % OUT_RING_SIZE;
        buf[i * 2 + 0] = out_ring[ri * 2 + 0];
        buf[i * 2 + 1] = out_ring[ri * 2 + 1];
    }
    atomic_store_explicit(&out_read_atomic, rd + avail, memory_order_release);
    return avail;
}

void spu_drain_output(uint32_t max_pairs) {
    uint32_t wr = atomic_load_explicit(&out_write_atomic, memory_order_acquire);
    uint32_t rd = atomic_load_explicit(&out_read_atomic, memory_order_relaxed);
    uint32_t avail = wr - rd;
    if (avail > max_pairs) avail = max_pairs;
    atomic_store_explicit(&out_read_atomic, rd + avail, memory_order_release);
}

/* ---- Init ---- */

void spu_init(void) {
    memset(&spu, 0, sizeof(spu));
    memset(out_ring, 0, sizeof(out_ring));
    atomic_store(&out_write_atomic, 0);
    atomic_store(&out_read_atomic, 0);
    spu.noise_level = 1;
    spu.out_buf = out_ring;
    spu.out_size = OUT_RING_SIZE;
}

SpuState *spu_state(void) {
    return &spu;
}
