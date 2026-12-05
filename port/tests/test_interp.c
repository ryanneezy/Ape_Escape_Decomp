/* test_interp.c: tests for interp_identity and tick_ring (T60b). */
#include "../src/runtime/interp_identity.h"
#include "../src/runtime/tick_ring.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static int16_t rot_a[3][3] = {
    {4096, 0, 0},
    {0, 4096, 0},
    {0, 0, 4096}
};
static int32_t trans_a[3] = {100, 200, 300};

static int16_t rot_b[3][3] = {
    {4096, 100, 0},
    {-100, 4096, 0},
    {0, 0, 4096}
};
static int32_t trans_b[3] = {200, 400, 600};

static void test_hash_deterministic(void) {
    uint32_t h1 = interp_identity_hash(rot_a, trans_a, 0x1000, 0xABCD);
    uint32_t h2 = interp_identity_hash(rot_a, trans_a, 0x1000, 0xABCD);
    assert(h1 == h2);
    printf("  hash_deterministic: OK\n");
}

static void test_hash_different(void) {
    uint32_t h1 = interp_identity_hash(rot_a, trans_a, 0x1000, 0xABCD);
    uint32_t h2 = interp_identity_hash(rot_b, trans_b, 0x1000, 0xABCD);
    assert(h1 != h2);
    uint32_t h3 = interp_identity_hash(rot_a, trans_a, 0x2000, 0xABCD);
    assert(h1 != h3);
    printf("  hash_different: OK\n");
}

static void test_identity_fill(void) {
    InterpIdentity id;
    interp_identity_fill(&id, rot_a, trans_a, 0x1000, 0xABCD);
    assert(id.valid == 1);
    assert(id.vert_addr == 0x1000);
    assert(id.call_site == 0xABCD);
    assert(id.rot[0][0] == 4096);
    assert(id.trans[2] == 300);
    assert(id.hash != 0);
    printf("  identity_fill: OK\n");
}

static void test_tick_ring_match(void) {
    TickRing ring;
    tick_ring_init(&ring);

    /* Tick 0: add one draw. */
    tick_ring_begin_tick(&ring);
    InterpIdentity id0;
    interp_identity_fill(&id0, rot_a, trans_a, 0x1000, 0xABCD);
    tick_ring_add_draw(&ring, &id0);
    tick_ring_end_tick(&ring);

    /* Tick 1: add same object with different matrix. */
    tick_ring_begin_tick(&ring);
    InterpIdentity id1;
    interp_identity_fill(&id1, rot_b, trans_b, 0x1000, 0xABCD);
    tick_ring_add_draw(&ring, &id1);

    /* Match should find tick 0's identity. */
    const InterpIdentity *matched = tick_ring_match(&ring, &id1);
    assert(matched != NULL);
    assert(matched->vert_addr == 0x1000);
    assert(matched->rot[0][0] == 4096);
    assert(matched->trans[0] == 100);

    tick_ring_end_tick(&ring);
    printf("  tick_ring_match: OK\n");
}

static void test_tick_ring_no_match(void) {
    TickRing ring;
    tick_ring_init(&ring);

    tick_ring_begin_tick(&ring);
    InterpIdentity id0;
    interp_identity_fill(&id0, rot_a, trans_a, 0x1000, 0xABCD);
    tick_ring_add_draw(&ring, &id0);
    tick_ring_end_tick(&ring);

    tick_ring_begin_tick(&ring);
    InterpIdentity id_new;
    interp_identity_fill(&id_new, rot_b, trans_b, 0x2000, 0xFFFF);
    const InterpIdentity *matched = tick_ring_match(&ring, &id_new);
    assert(matched == NULL);
    tick_ring_end_tick(&ring);
    printf("  tick_ring_no_match: OK\n");
}

static void test_lerp_trans(void) {
    int32_t out[3];

    interp_lerp_trans(out, trans_a, trans_b, 0.0f);
    assert(out[0] == 100 && out[1] == 200 && out[2] == 300);

    interp_lerp_trans(out, trans_a, trans_b, 1.0f);
    assert(out[0] == 200 && out[1] == 400 && out[2] == 600);

    interp_lerp_trans(out, trans_a, trans_b, 0.5f);
    assert(out[0] == 150 && out[1] == 300 && out[2] == 450);

    printf("  lerp_trans: OK\n");
}

static void test_lerp_rot(void) {
    int16_t out[3][3];

    interp_lerp_rot(out, rot_a, rot_b, 0.0f);
    assert(out[0][0] == 4096 && out[0][1] == 0);

    interp_lerp_rot(out, rot_a, rot_b, 1.0f);
    assert(out[0][0] == 4096 && out[0][1] == 100);
    assert(out[1][0] == -100);

    interp_lerp_rot(out, rot_a, rot_b, 0.5f);
    assert(out[0][1] == 50);
    assert(out[1][0] == -50);

    printf("  lerp_rot: OK\n");
}

static void test_tick_ring_overflow(void) {
    TickRing ring;
    tick_ring_init(&ring);

    tick_ring_begin_tick(&ring);
    InterpIdentity id;
    interp_identity_fill(&id, rot_a, trans_a, 0x1000, 0xABCD);
    for (int i = 0; i < INTERP_MAX_DRAWS + 100; i++) {
        id.vert_addr = (uint32_t)(0x1000 + i * 4);
        id.call_site = (uint32_t)(0xA000 + i);
        tick_ring_add_draw(&ring, &id);
    }
    const TickSlot *slot = tick_ring_current(&ring);
    assert(slot->count == INTERP_MAX_DRAWS);
    tick_ring_end_tick(&ring);
    printf("  tick_ring_overflow: OK\n");
}

int main(void) {
    printf("test_interp:\n");
    test_hash_deterministic();
    test_hash_different();
    test_identity_fill();
    test_tick_ring_match();
    test_tick_ring_no_match();
    test_lerp_trans();
    test_lerp_rot();
    test_tick_ring_overflow();
    printf("all passed\n");
    return 0;
}
