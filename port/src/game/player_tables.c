/* player_tables.c — native definitions for player function-pointer tables.
 *
 * On PS1 these live in .data as raw code addresses.  The decomp's assembly
 * provides them for the PS1 build; on native we need real function pointers.
 * Each table here overrides the weak zero-filled stub in link_stubs.c.
 */
#include <stdint.h>
typedef int32_t s32;

/* ---- condition functions (player.c) ---- */
extern s32  PlayerCond_Never_80064B50(void);
extern s32  PlayerCond_FlickForward_80064B84(void);
extern s32  PlayerCond_FlickSideNeg_80064FF0(void);
extern s32  PlayerCond_FlickSidePos_8006507C(void);
extern s32  PlayerCond_R3Held_80065108(void);
extern s32  PlayerCond_RightSpinning_80065138(void);
extern s32  PlayerCond_RightSpinPos_80065224(void);
extern s32  PlayerCond_RightSpinNeg_80065234(void);
extern s32  PlayerCond_RightStickNeutral_80065244(void);
extern s32  PlayerCond_RightFlickSlow_80065254(void);
extern s32  PlayerCond_RightFlickFast_80065264(void);
extern s32  PlayerCond_L3Held_80065274(void);
extern s32  PlayerCond_StickNeutral_800652A4(void);
extern s32  PlayerCond_StickMid_800652C4(void);
extern s32  PlayerCond_StickFull_800652D4(void);
extern s32  PlayerCond_StickHard_800652E4(void);
extern s32  PlayerCond_RightStickHard_800652FC(void);
extern s32  PlayerCond_StickPartial_80065314(void);
extern s32  PlayerCond_RightStickPartial_8006532C(void);
extern s32  PlayerCond_OnGround_80065344(void);
extern s32  PlayerCond_GroundWithin3VelSteps_80065378(void);
extern s32  PlayerCond_PushingObject_80065420(void);
extern s32  PlayerCond_ContactBits24Is8_8006549C(void);
extern s32  PlayerCond_ContactBits24Not8_800654B8(void);
extern s32  PlayerCond_Falling_800654D4(void);

/* ---- action functions (player.c) ---- */
extern void PlayerAct_Jump_80065C80(void);
extern void PlayerAct_JumpBoost_80065D7C(void);
extern void PlayerAct_JumpJusp3_80065DC8(void);
extern void PlayerAct_HipDrop_80065E4C(void);
extern void PlayerAct_JumpJusp2_80065E78(void);
extern void PlayerAct_FlyStart_80065EFC(void);
extern void Player_FlyStep_80065F34(void);
extern void PlayerAct_FlyStartJump_80066028(void);
extern void PlayerAct_FlyStartTwoStepJump_80066050(void);
extern void PlayerAct_StartBlink_80066078(void);
extern void PlayerAct_ClubSpinBoost_80066088(void);
extern void PlayerAct_DeathInWater_800660F4(void);
extern void PlayerAct_SlingshotFire_80066128(void);
extern void PlayerAct_ImpulseForward_80066148(void);
extern void PlayerAct_NegateScratchXZ_8006617C(void);
extern void PlayerAct_TurnAround_800661A0(void);
extern void PlayerAct_TurnAroundJump_800661C8(void);
extern void PlayerAct_Empty_800661F0(void);
extern void PlayerAct_AimRightStick_800661F8(void);
extern void PlayerAct_TwoStepJump_80066234(void);
extern void PlayerAct_LedgeLetGo_8006633C(void);
extern void PlayerAct_ClimbJumpOff_800663B8(void);
extern void PlayerAct_SegmentLetGo_80066494(void);
extern void PlayerAct_AnimSpeedNormal_80066530(void);
extern void PlayerAct_AnimSpeedHalf_80066540(void);
extern void PlayerAct_SwingStart_80066550(void);
extern void PlayerAct_AimTurn30Neg_80066590(void);
extern void PlayerAct_AimTurn30Pos_800665C8(void);
extern void PlayerAct_SlingshotAimStart_80066600(void);
extern void PlayerAct_SlingshotAimEnd_80066620(void);
extern void PlayerAct_ResetOxygen_80066640(void);
extern void PlayerAct_ClubSpinTurn90Neg_80066658(void);
extern void PlayerAct_ClubSpinTurn90Pos_8006669C(void);
extern void PlayerAct_Turn90Neg_800666E0(void);
extern void PlayerAct_Turn90Pos_80066704(void);
extern void PlayerAct_AimOnRightTurn_80066728(void);
extern void PlayerAct_BounceHalf_8006677C(void);
extern void PlayerAct_ClubSpinStart_800667A4(void);
extern void PlayerAct_Land_800667D0(void);

/* ---- script callback functions ---- */
extern void Player_SpawnGroundEffect_8006B710(void);
extern void Player_SpawnPuff_8006B76C(void);
extern void PlayerScript_Empty_8006B764(void);
extern void Player_GroundImpact_8006BFE4(void);
extern void StunClub_InitSpin_8007AA7C(void);

/* ---- extended conditions (indices 25-68, contiguous with main table on PS1) ---- */
extern s32  PlayerCond_JumpHeld_80064B58(void);
extern s32  PlayerCond_JumpPressed_80064B68(void);
extern s32  PlayerCond_RightTurnPos_8006550C(void);
extern s32  PlayerCond_RightTurnNeg_80065598(void);
extern s32  PlayerCond_NoCookies_80065B80(void);
extern s32  PlayerCond_AnimDone_80065BCC(void);
extern s32  PlayerCond_AlwaysFalse_80065C08(void);
extern s32  PlayerCond_Stopped_80065C10(void);
extern s32  PlayerCond_FlickBack_80064C1C(void);
extern s32  PlayerCond_RightSpinFast_80065148(void);
extern s32  PlayerCond_NetFlickForward_8006518C(void);
extern s32  PlayerCond_SlingshotPullBack_800651D8(void);
extern s32  PlayerCond_StickBack_80064FBC(void);
extern s32  PlayerCond_TwoStepJumpPressed_8006573C(void);
extern s32  PlayerCond_StickSidePos_800657A8(void);
extern s32  PlayerCond_StickSideNeg_800657C0(void);
extern s32  PlayerCond_StickSide_800657D0(void);
extern s32  PlayerCond_NeutralWhileMoving_800657F0(void);
extern s32  PlayerCond_RightFlickAny_80065840(void);
extern s32  PlayerCond_EnterWater_80065850(void);
extern int  PlayerCond_InWater_80065948(void);
extern s32  PlayerCond_StandInWater_80065964(void);
extern s32  PlayerCond_ContactSurface3B_800659E0(void);
extern s32  PlayerCond_JumpOutOfWater_80065A0C(void);
extern s32  PlayerCond_SlideJumpPressed_80065A84(void);
extern s32  PlayerCond_L3Pressed_80065B48(void);
extern s32  PlayerCond_RightTurnPosAtStart_80065624(void);
extern s32  PlayerCond_RightTurnNegAtStart_8006568C(void);
extern s32  PlayerCond_HoldsRadarPunchOrCar_800656F4(void);
extern s32  PlayerCond_RightPulledBack_80064C9C(void);
extern s32  PlayerCond_StickSlight_800652B4(void);
extern s32  PlayerCond_ClubSpinContinue_80064CD4(void);
extern s32  PlayerCond_FacingTarget_80064D28(void);
extern s32  PlayerCond_RightHeldSideNeg_80064D78(void);
extern s32  PlayerCond_RightHeldSidePos_80064DAC(void);
extern s32  PlayerCond_PushTimerDone_80064E40(void);
extern s32  PlayerCond_GroundBehind_80064E64(void);
extern s32  PlayerCond_RightSpinOrShake_80064ECC(void);
extern s32  PlayerCond_AnimDoneRandom_80064F0C(void);
extern s32  PlayerCond_NoMoveInput_80064F58(void);
extern s32  PlayerCond_StickForward_80064F88(void);
extern s32  PlayerCond_HoopDashing_80065BB4(void);
extern s32  PlayerCond_RightHeldForward_80064DDC(void);
extern s32  PlayerCond_RightHeldBack_80064E0C(void);

/* ================================================================
 * Table definitions — indices match the PS1 .data layout exactly.
 * ================================================================ */

s32 (*D_800B0378_playerConditions[69])(void) = {
    /* [ 0] */ (s32(*)(void))PlayerCond_Never_80064B50,
    /* [ 1] */ (s32(*)(void))PlayerCond_FlickForward_80064B84,
    /* [ 2] */ (s32(*)(void))PlayerCond_FlickSideNeg_80064FF0,
    /* [ 3] */ (s32(*)(void))PlayerCond_FlickSidePos_8006507C,
    /* [ 4] */ (s32(*)(void))PlayerCond_R3Held_80065108,
    /* [ 5] */ (s32(*)(void))PlayerCond_RightSpinning_80065138,
    /* [ 6] */ (s32(*)(void))PlayerCond_RightSpinPos_80065224,
    /* [ 7] */ (s32(*)(void))PlayerCond_RightSpinNeg_80065234,
    /* [ 8] */ (s32(*)(void))PlayerCond_RightStickNeutral_80065244,
    /* [ 9] */ (s32(*)(void))PlayerCond_RightFlickSlow_80065254,
    /* [10] */ (s32(*)(void))PlayerCond_RightFlickFast_80065264,
    /* [11] */ (s32(*)(void))PlayerCond_L3Held_80065274,
    /* [12] */ (s32(*)(void))PlayerCond_StickNeutral_800652A4,
    /* [13] */ (s32(*)(void))PlayerCond_StickMid_800652C4,
    /* [14] */ (s32(*)(void))PlayerCond_StickFull_800652D4,
    /* [15] */ (s32(*)(void))PlayerCond_StickHard_800652E4,
    /* [16] */ (s32(*)(void))PlayerCond_RightStickHard_800652FC,
    /* [17] */ (s32(*)(void))PlayerCond_StickPartial_80065314,
    /* [18] */ (s32(*)(void))PlayerCond_RightStickPartial_8006532C,
    /* [19] */ (s32(*)(void))PlayerCond_OnGround_80065344,
    /* [20] */ (s32(*)(void))PlayerCond_GroundWithin3VelSteps_80065378,
    /* [21] */ (s32(*)(void))PlayerCond_PushingObject_80065420,
    /* [22] */ (s32(*)(void))PlayerCond_ContactBits24Is8_8006549C,
    /* [23] */ (s32(*)(void))PlayerCond_ContactBits24Not8_800654B8,
    /* [24] */ (s32(*)(void))PlayerCond_Falling_800654D4,
    /* --- extended: on PS1 these follow immediately in memory (D_800B03DC) --- */
    /* [25] */ (s32(*)(void))PlayerCond_JumpHeld_80064B58,
    /* [26] */ (s32(*)(void))PlayerCond_JumpPressed_80064B68,
    /* [27] */ (s32(*)(void))PlayerCond_RightTurnPos_8006550C,
    /* [28] */ (s32(*)(void))PlayerCond_RightTurnNeg_80065598,
    /* [29] */ (s32(*)(void))PlayerCond_NoCookies_80065B80,
    /* [30] */ (s32(*)(void))PlayerCond_AnimDone_80065BCC,
    /* [31] */ (s32(*)(void))PlayerCond_AlwaysFalse_80065C08,
    /* [32] */ (s32(*)(void))PlayerCond_Stopped_80065C10,
    /* [33] */ (s32(*)(void))PlayerCond_FlickBack_80064C1C,
    /* [34] */ (s32(*)(void))PlayerCond_RightSpinFast_80065148,
    /* [35] */ (s32(*)(void))PlayerCond_NetFlickForward_8006518C,
    /* [36] */ (s32(*)(void))PlayerCond_SlingshotPullBack_800651D8,
    /* [37] */ (s32(*)(void))PlayerCond_StickBack_80064FBC,
    /* [38] */ (s32(*)(void))PlayerCond_TwoStepJumpPressed_8006573C,
    /* [39] */ (s32(*)(void))PlayerCond_StickSidePos_800657A8,
    /* [40] */ (s32(*)(void))PlayerCond_StickSideNeg_800657C0,
    /* [41] */ (s32(*)(void))PlayerCond_StickSide_800657D0,
    /* [42] */ (s32(*)(void))PlayerCond_NeutralWhileMoving_800657F0,
    /* [43] */ (s32(*)(void))PlayerCond_RightFlickAny_80065840,
    /* --- extended: on PS1 these continue contiguously to 0x800B048C --- */
    /* [44] */ (s32(*)(void))PlayerCond_EnterWater_80065850,
    /* [45] */ (s32(*)(void))PlayerCond_InWater_80065948,
    /* [46] */ (s32(*)(void))PlayerCond_StandInWater_80065964,
    /* [47] */ (s32(*)(void))PlayerCond_ContactSurface3B_800659E0,
    /* [48] */ (s32(*)(void))PlayerCond_JumpOutOfWater_80065A0C,
    /* [49] */ (s32(*)(void))PlayerCond_SlideJumpPressed_80065A84,
    /* [50] */ (s32(*)(void))PlayerCond_L3Pressed_80065B48,
    /* [51] */ (s32(*)(void))PlayerCond_RightTurnPosAtStart_80065624,
    /* [52] */ (s32(*)(void))PlayerCond_RightTurnNegAtStart_8006568C,
    /* [53] */ (s32(*)(void))PlayerCond_HoldsRadarPunchOrCar_800656F4,
    /* [54] */ (s32(*)(void))PlayerCond_RightPulledBack_80064C9C,
    /* [55] */ (s32(*)(void))PlayerCond_StickSlight_800652B4,
    /* [56] */ (s32(*)(void))PlayerCond_ClubSpinContinue_80064CD4,
    /* [57] */ (s32(*)(void))PlayerCond_FacingTarget_80064D28,
    /* [58] */ (s32(*)(void))PlayerCond_RightHeldSideNeg_80064D78,
    /* [59] */ (s32(*)(void))PlayerCond_RightHeldSidePos_80064DAC,
    /* [60] */ (s32(*)(void))PlayerCond_PushTimerDone_80064E40,
    /* [61] */ (s32(*)(void))PlayerCond_GroundBehind_80064E64,
    /* [62] */ (s32(*)(void))PlayerCond_RightSpinOrShake_80064ECC,
    /* [63] */ (s32(*)(void))PlayerCond_AnimDoneRandom_80064F0C,
    /* [64] */ (s32(*)(void))PlayerCond_NoMoveInput_80064F58,
    /* [65] */ (s32(*)(void))PlayerCond_StickForward_80064F88,
    /* [66] */ (s32(*)(void))PlayerCond_HoopDashing_80065BB4,
    /* [67] */ (s32(*)(void))PlayerCond_RightHeldForward_80064DDC,
    /* [68] */ (s32(*)(void))PlayerCond_RightHeldBack_80064E0C,
};

void (*D_800B048C_playerActions[40])(void) = {
    /* [ 0] */ (void(*)(void))PlayerCond_Never_80064B50,
    /* [ 1] */ PlayerAct_Jump_80065C80,
    /* [ 2] */ PlayerAct_JumpBoost_80065D7C,
    /* [ 3] */ PlayerAct_JumpJusp3_80065DC8,
    /* [ 4] */ PlayerAct_HipDrop_80065E4C,
    /* [ 5] */ PlayerAct_JumpJusp2_80065E78,
    /* [ 6] */ PlayerAct_FlyStart_80065EFC,
    /* [ 7] */ Player_FlyStep_80065F34,
    /* [ 8] */ PlayerAct_SlingshotFire_80066128,
    /* [ 9] */ PlayerAct_ImpulseForward_80066148,
    /* [10] */ PlayerAct_NegateScratchXZ_8006617C,
    /* [11] */ PlayerAct_TurnAround_800661A0,
    /* [12] */ PlayerAct_Land_800667D0,
    /* [13] */ PlayerAct_TurnAroundJump_800661C8,
    /* [14] */ PlayerAct_Empty_800661F0,
    /* [15] */ PlayerAct_AimRightStick_800661F8,
    /* [16] */ PlayerAct_AimOnRightTurn_80066728,
    /* [17] */ PlayerAct_BounceHalf_8006677C,
    /* [18] */ PlayerAct_ClubSpinStart_800667A4,
    /* [19] */ PlayerAct_TwoStepJump_80066234,
    /* [20] */ PlayerAct_LedgeLetGo_8006633C,
    /* [21] */ PlayerAct_ClimbJumpOff_800663B8,
    /* [22] */ PlayerAct_SegmentLetGo_80066494,
    /* [23] */ PlayerAct_AnimSpeedNormal_80066530,
    /* [24] */ PlayerAct_AnimSpeedHalf_80066540,
    /* [25] */ PlayerAct_SwingStart_80066550,
    /* [26] */ PlayerAct_AimTurn30Neg_80066590,
    /* [27] */ PlayerAct_AimTurn30Pos_800665C8,
    /* [28] */ PlayerAct_SlingshotAimStart_80066600,
    /* [29] */ PlayerAct_SlingshotAimEnd_80066620,
    /* [30] */ PlayerAct_ResetOxygen_80066640,
    /* [31] */ PlayerAct_ClubSpinTurn90Neg_80066658,
    /* [32] */ PlayerAct_ClubSpinTurn90Pos_8006669C,
    /* [33] */ PlayerAct_Turn90Neg_800666E0,
    /* [34] */ PlayerAct_Turn90Pos_80066704,
    /* [35] */ PlayerAct_FlyStartJump_80066028,
    /* [36] */ PlayerAct_FlyStartTwoStepJump_80066050,
    /* [37] */ PlayerAct_StartBlink_80066078,
    /* [38] */ PlayerAct_ClubSpinBoost_80066088,
    /* [39] */ PlayerAct_DeathInWater_800660F4,
};

s32 (*D_800B035C_playerScriptCallbacks[7])(void) = {
    /* [0] */ (s32(*)(void))PlayerCond_Never_80064B50,
    /* [1] */ (s32(*)(void))Player_GroundImpact_8006BFE4,
    /* [2] */ (s32(*)(void))Player_SpawnGroundEffect_8006B710,
    /* [3] */ (s32(*)(void))Player_SpawnPuff_8006B76C,
    /* [4] */ (s32(*)(void))PlayerScript_Empty_8006B764,
    /* [5] */ (s32(*)(void))PlayerCond_Never_80064B50,
    /* [6] */ (s32(*)(void))StunClub_InitSpin_8007AA7C,
};

int (*D_800B03DC_playerCond25[3])(void) = {
    /* [0] */ (int(*)(void))PlayerCond_JumpHeld_80064B58,
    /* [1] */ (int(*)(void))PlayerCond_JumpPressed_80064B68,
    /* [2] */ (int(*)(void))PlayerCond_RightTurnPos_8006550C,
};
