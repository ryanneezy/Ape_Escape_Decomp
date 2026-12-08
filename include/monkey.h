#ifndef MONKEY_H
#define MONKEY_H

#include "gadget.h"

// One monkey: an entry of D_800E55C0_monkeys[8] (stride 0x250, cleared as 0x94
// words by Game_ResetActors_80010B50). The first 0x60 bytes are the object header shared
// with the player and the RC car (model, position, collision shape).
// Fields are named only where the code or an in-game check proves the
// meaning; the rest keep their offset name, with a
// comment on what the code does with them.
// Monkey.lampClut values (Monkey_LampColour_80039BB0). Monkey_UpdateLamp_80039C58 maps them to glow
// modes 0 / 1 / 2, which Effect_DrawGlow_8006AC50 draws blue / yellow / red. The game's help text:
// blue "all's well", yellow "it's on guard", red "in a panic", and the lamp turns red when the
// monkeys notice Spike (PAL .bin 0x2C52D1 / 0x2C52E8 / 0x2C5304 / 0x2C5340). Red is the alerted value.
#define LAMP_BLUE 0         // calm
#define LAMP_YELLOW 0x1C0   // on guard: flags bit 19, or alerted with the lost-sight count flags.b[1] within 1 of Monkey_LostSightLimit (limit - b[1] < 2; the limit is always 2, so at least one lost-sight check)
#define LAMP_RED 0x380      // alerted

// Monkey.state values (field 0x7A): 4 while the monkey roams; 3 once it is caught
// (Monkey_Think_800412D0 sets 3 on a net hit); 0 a monkey that has not been in the near set since the scene loaded
// (it goes 0 -> 4 when a near-set pass takes it in); 1 the active monkey left out of the near set, the farthest from
// Spike, at each Monkeys_SelectNearest_800426E4 pass (back to 4 when Spike comes near). A netted monkey vanished and
// stayed 3 for the 600 VSyncs watched: it leaves the near set, so Monkey_Think_800412D0 never runs its catchFlash -> 2
// step. (seen in game; the net-hit write and the near-set reason from the code)
// GONE (2), out of play. Its readers, from the code: Monkey_Think_800412D0 returns at once (as for NOT_YET_NEAR),
// Monkeys_ThinkNear_800424F4 and Monkeys_UpdateNear_80042B88 skip the slot (Monkey_IsOffscreen_80039404 reports it
// off screen), Monkey_RoomCaughtCheck_80097534 counts it with CAUGHT, and Monkeys_RestoreStates_80033318 signals the
// zako a monkey on MONKEY_NODE_ON_ZAKO rides. Its writers:
// Monkeys_SaveStates_800334E8 saves a CAUGHT monkey as 2 when the room is left and RestoreStates writes it back when
// the room is entered again; Monkey_Think at the catchFlash's end and in room 0x46 at hp below 0; Time Station's
// random-monkey mechanism; Monkeys_InitRoom_800395AC's start value for all eight slots (in a room with monkeys
// RestoreStates then copies every slot's saved byte, 0 for a slot the room does not use). Seen in RAM in Time Attack
// in Jungle River room 0x06: monkey 0 netted (4 -> 3), out through a door to room 0x07 (the slot then room 0x07's
// monkey, 4) and back: it read 2 from the first row in room 0x06 to the record's end, 265 VSyncs, monkeys 1 and 2 read
// 4. Set-up: the Time Net put in Spike's hand by a RAM write; Spike placed by hand 120 beside the monkey (+x) before
// each of three right-stick swings (14 VSyncs each) and at each door zone's centre every 5 VSyncs until the room
// changed; cookies held at 5 by hand. After the catch Spike read the net's state 0x81 for 66 VSyncs and 0x83 for 168
// with no input, to the first door (what held them not told apart); no hurt, fall or death.
#define MONKEY_STATE_NOT_YET_NEAR 0
#define MONKEY_STATE_FAR 1
#define MONKEY_STATE_GONE 2
#define MONKEY_STATE_CAUGHT 3
#define MONKEY_STATE_ACTIVE 4

// Monkey.action values (Monkey_SetAction_80033240, D_800AEA20_monkeyActionInfo index).
// Action 4 is the edge jump (MonkeyAct_Jump_8003F550, seen in game). The attack actions are named after the
// developers' "MON PRM" debug window labels of their attack slots (D_800AEC94_monkeyAttackSlots[slot].action; slots 5
// and 6, actions 0x38 and 0x39, have no label) (game text).
#define MONKEY_ACTION_JUMP 0x04
#define MONKEY_ACTION_COCONUT 0x1B      // slot 3 "Coconut"
#define MONKEY_ACTION_STONE 0x1C        // slot 4 "Stone"
#define MONKEY_ACTION_MGUN 0x21         // slot 0 "Mgun"
#define MONKEY_ACTION_MISSILE 0x22      // slot 1 "Missile"
#define MONKEY_ACTION_BANANA 0x23       // slot 2 "Banana"
#define MONKEY_ACTION_SCRATCH 0x37      // slot 7 "Scratch"
// Actions set by one named function only (from the code), or seen in game where the line says (game). The rest stay
// numbers.
#define MONKEY_ACTION_IDLE 0x01         // Monkey_StartIdle_80036320
#define MONKEY_ACTION_NOTICE 0x07       // Monkey_StartNotice_80035800
#define MONKEY_ACTION_RUN_ATTACK 0x08   // the run in which Monkey_PickRunAttack_80037440 throws (game)
#define MONKEY_ACTION_SWIM_TURNING 0x0C // Monkey_StartSwimTurning_80035F74 (game)
#define MONKEY_ACTION_HIDDEN_MOVE 0x1D  // Monkey_StartHiddenMove_80035A10
#define MONKEY_ACTION_FLY 0x1E          // MonkeyAct_Fly_8003CDA4 (game)
#define MONKEY_ACTION_FLY_HIT 0x20      // Monkey_FlyHit_80035EC4 (game)
#define MONKEY_ACTION_SWIM 0x24         // Monkey_StartSwim_80035F3C (game)
#define MONKEY_ACTION_HOP 0x2A          // Monkey_StartHop_80036480
#define MONKEY_ACTION_FALL 0x2F         // Monkey_StartFall_80035D38
#define MONKEY_ACTION_LAND 0x30         // Monkey_Land_80035DF8
#define MONKEY_ACTION_JUMP_UP 0x31      // MonkeyAct_JumpUp_8003FD9C (game)
#define MONKEY_ACTION_NODE_ANIM_START 0x32 // Monkey_StartNodeAnim_80035938
#define MONKEY_ACTION_NODE_ANIM_END 0x34   // Monkey_EndNodeAnim (game, 800335F0)
#define MONKEY_ACTION_FLY_END 0x36      // Monkey_EndFly_80035E8C (game)
#define MONKEY_ACTION_DASH 0x3D         // Monkey_StartDash_800360F8
#define MONKEY_ACTION_DASH_BRAKE 0x3E   // Monkey_StartDashBrake_8003614C
#define MONKEY_ACTION_DASH_STOP 0x3F    // Monkey_StartDashStop_80036194
// Seen in game (times in VSyncs): the calm walk (2, alerted 0); the alerted run after the notice (7 -> 3, alerted 1);
// a Stun Club hit: 5 for 30 VSyncs (Monkey_TakeHit_80035BF0), 0x25 for 12, then 6 (after 6 the code starts
// Monkey_StartLookAtTarget_800363C4 if calm, else Monkey_Decide_800378E0).
#define MONKEY_ACTION_WALK 0x02
#define MONKEY_ACTION_RUN 0x03
#define MONKEY_ACTION_HIT 0x05
#define MONKEY_ACTION_GET_UP 0x06
#define MONKEY_ACTION_KNOCKED_DOWN 0x25
// Seen in game: a Stun Club spin (attack 0x14, hit power 0x10) gives 0x40, hp 1000 -> 700, for 28 VSyncs and then a
// new decision with no knock-down; a Magic Punch (attack 0x836, power 0x30) gives 0x41, hp 1000 -> 500, for 30 VSyncs
// and then 0x25 (actionTimer 0x28 in the code). 0x40 is also what a hit sets on an action whose hit response is 1.
#define MONKEY_ACTION_HIT_LIGHT 0x40
#define MONKEY_ACTION_HIT_STRONG 0x41

// Monkey.flags.w bits written by one function only, from the code (monkey.c): the rest stay numbers.
#define MONKEY_FLAG_TURNED_TO_TARGET 0x2000000  // set only by Monkey_TurnToTarget_8003CC5C, cleared by Monkey_Think each frame
#define MONKEY_FLAG_TARGET_DETECTED 0x10000000  // written only by Monkey_DetectTarget_800405E4: set when it returns 1

// Bit 18. The only reader is Radar_CanTrackMonkey_8009A25C; Monkey_SetEdge_8003B694 clears it on an edge with
// MONKEY_EDGE_NO_RADAR and sets it on any other edge (from the code; seen clear in game while a monkey is on such an
// edge, the radar itself not used).
#define MONKEY_FLAG_RADAR_TRACKABLE 0x40000
// Bit 19. Set only by Monkey_StartLookAtTarget_800363C4 (called from Monkey_Think). Seen in game: when it was set the
// lamp value became LAMP_YELLOW and the lamp showed yellow; the notice (action 7) cleared it and the lamp value became
// LAMP_RED (red on screen).
#define MONKEY_FLAG_ON_GUARD 0x80000
// Bit 21. Set when a hit, a fall or a landing plays SE 0x4E (Monkey_TakeHit_80035BF0, Monkey_StartFall_80035D38,
// Monkey_Land_80035DF8), which they skip while it is set; Monkeys_Update_80042E38 clears it once the hit reaction is
// over (from the code). Seen in game: each Stun Club hit played 0x4E once and set the bit; it stayed set through
// actions 5, 0x25 and 6 and was cleared 2 VSyncs after the monkey was back in action 1.
#define MONKEY_FLAG_HIT_SOUND_PLAYED 0x200000
// Bit 24. Set by MonkeyAct_Fly_8003CDA4 when a flying monkey's hp is 400 or less; cleared by Monkey_StartFly_8003583C
// (from the code). Seen in game with a flying monkey's hp set to 400 by hand: the saucer flew to a node trailing black smoke, came
// down and exploded (Monkey_EndFly, action MONKEY_ACTION_FLY_END, hp back to 1000), and the monkey went on on foot with
// the bit still set.
#define MONKEY_FLAG_FLY_CRASHING 0x1000000
// Bit 30. Monkey_Hide_80036B44's flag (see the flags comment in Monkey). Seen in game: a monkey that jumped onto a
// hanging pot took an edge with MONKEY_EDGE_HIDDEN and the bit was set; it was then no longer drawn, the pot's lid was
// open, and it stayed hidden.
#define MONKEY_FLAG_HIDDEN 0x40000000
// Bit 20. Set by Monkey_EnterNode_80040DB0 whenever one of its node triggers started an action, cleared by
// Monkey_Think_800412D0 each update; while set, the alerted and calm decisions return at once (from the code). Seen in
// game: set by EnterNode (called from Monkey_SelectNode_8003B094) as the monkey in a hanging pot stopped in action 0,
// cleared 2 VSyncs later by Monkey_Think.
#define MONKEY_FLAG_NODE_ACTION_STARTED 0x100000
// Bit 22. Cleared on every node arrival and set by the branches of Monkey_EnterNode_80040DB0 for the four wait flags
// (node flags 4, 8, 0x8000, 0x10000); while set, Monkey_StartEdgeAction_80036CF0 starts no edge
// action (from the code). Seen in game: set as the monkey stopped in action 0 inside a hanging pot, at a node with
// flag 0x10000 (the branch from the code).
#define MONKEY_FLAG_NODE_WAIT 0x400000
// Bit 23. Monkey_SetEdge_8003B694 clears it on an edge with MONKEY_EDGE_NO_ATTACKS and sets it on any other edge, and
// it gates every attack pick (Monkey_PickAttack_800373AC, Monkey_PickRunAttack_80037440, Monkey_PickFlyAttack_800374D8)
// (from the code; in game only the bit following the edge was seen, no attack pick).
#define MONKEY_FLAG_ATTACKS_ALLOWED 0x800000
// Bit 27. Set by Monkey_SpreadGoalField_8004088C when a spread step reached no new node, cleared by
// Monkey_ClearGoalField_80040810 and by the spread and routing code once the field is used (from the code; in game only
// those writers were seen, and nothing on screen shows it).
#define MONKEY_FLAG_GOAL_FIELD_DONE 0x8000000
// Bit 26. Monkey_EnterNode_80040DB0 sets it on arrival at a node with node flag 0x20 and clears it at any other node;
// with it set, the alerted decision picks MonkeyAct_InPlace (action 0xB) when Spike is 300-1500 away, and the routing
// cone narrows to rcos(0x38) (from the code). Seen in game: a monkey with the bit set noticed Spike 800 away (action 7)
// and then stayed in action 0xB, its position unchanged; the same setup with the bit clear ran after its notice.
#define MONKEY_FLAG_HOLD_NODE 0x4000000
// Bit 29 stays a number: seen set in game with MONKEY_FLAG_TARGET_DETECTED at the notice, by
// Monkey_DetectTarget_800405E4's line-of-sight store, and nothing reads it in C.

// Monkey.edgeFlags / MonkeyEdge.flags bits (the other bits stay numbers).
// 0x4000: Monkey_Think hides the monkey while it is on the edge and Monkeys_UpdateNear does not draw it (from the
// code; seen in game, see MONKEY_FLAG_HIDDEN above).
#define MONKEY_EDGE_HIDDEN 0x4000
// 0x4000000: Monkey_SetEdge_8003B694 clears MONKEY_FLAG_RADAR_TRACKABLE on it (from the code; seen clear on such edges
// in game).
#define MONKEY_EDGE_NO_RADAR 0x4000000
// 0x200: Monkey_SetEdge_8003B694 sets Monkey.avoidNode to the node the edge starts from, Monkey_PushNode_800350A0 sets
// it to the previous node on arrival, and Monkey_StartEdgeAction_80036CF0, Monkey_DecideAlert_80037570 and
// Monkey_DecideCalm_80037928 leave it instead of resetting it to -1 (from the code; in game only SetEdge was seen
// writing it).
#define MONKEY_EDGE_AVOID_FROM_NODE 0x200
// 0x2000: the only reader is Monkey_SetEdge_8003B694, which clears MONKEY_FLAG_ATTACKS_ALLOWED on it (from the code).
#define MONKEY_EDGE_NO_ATTACKS 0x2000
// 0x2: on such an edge the move actions (MonkeyAct_MoveCalm, _MoveAlert, _Dash, _DashBrake) add the velocity's y to
// the monkey's y, Monkey_ReachedDest_8003518C measures the distance in 3D (destDist3D), Monkey_Think_800412D0 takes
// its y from the edge (Monkey_EdgeY_80040D1C) instead of the ground, and Monkey_Init_8003A434 /
// MonkeyAct_InPlace_8003DC9C do not put it on the ground, and Monkey_UpdateDest_80035494 measures a climbing
// monkey's distance from 0xC8 above it (from the code; not watched in the running game).
#define MONKEY_EDGE_3D 0x2
// 0x8000: when a hit or knock-down action ends on such an edge the monkey falls (Monkey_StartFall_80035D38); on it an
// attack hit skips the on-zako, action 0x1A / 0x35 / 9 and swimming tests (the action's own hit response still
// applies) and a type-3 body's touch counts in any action (from the code). Seen in RAM in Dexter's Island room 0x1A,
// with the Stun Club put in Spike's hand by hand, Spike placed by hand 150 beside a calm monkey on such an edge (facing
// written by hand toward it) and the right stick held up 4 VSyncs, twice: the first swing's hit took its hp 1000 -> 600
// (action 5), then action 0x25, then the fall action 0x2F for 31 VSyncs, 1,142 down in y with no x or z change, then
// the landing action 0x30 for 56. Spike fell from both placements; after the second he read PLAYER_STATE_SLIDE_FORWARD
// for 47 VSyncs, state 0x30 for 6 and PLAYER_STATE_KNOCKED_BACK for 42, with no input, causes not told apart.
#define MONKEY_EDGE_FALL_OFF 0x8000
// 0x80000: Monkey_Think_800412D0's hit branch does not take an attack contact (Monkey.hitKind 0xB) on such an edge;
// the fly hit, tested before it, still does (from the code). Seen in RAM in TV Tower room 0x3F: three Stun Club swings
// set up as above at a monkey on such an edge each read hitKind 0xB for 2 VSyncs; its hp stayed 1000 and no hit action
// started, where from the code its action (0x34), node and hitCooldown 0 would have let the hit through; Spike was
// never hurt.
#define MONKEY_EDGE_IGNORE_ATTACKS 0x80000
// 0x2000000: on such an edge Monkey_Init_8003A434 and Monkey_SetEdge_8003B694 give the monkey's shape
// COLLSHAPE_FLAG_NET_SKIPS as well as COLLSHAPE_FLAG_PUSHES_PLAYER, so the Time Net passes it by (from the code). Seen
// in RAM in room 0x3F, with the Time Net put in Spike's hand by hand and Spike placed by hand 150 beside the monkey
// (facing written by hand, the right stick held up 14 VSyncs, three times 30 VSyncs apart): collFlags read 0xC000 on
// every row, two swings ran (the third placement came during the second), no contact and no capture; in room 0x42 a
// monkey on an edge without the bit (collFlags 0x8000; like the room-0x3F monkey, in its node animation) was caught by
// the first swing set up the same way, Spike's state 0x80 lasting 96 VSyncs; all three placements and their 14-VSync
// stick holds fell inside it, the second and third during the capture. The room-0x3F edge also had bits 0x80000, 0x2000
// and 0x4000000, none read on the net's path (from the code). In another room-0x3F run set up the same way Spike went
// into PLAYER_STATE_DEATH 4 VSyncs after the first placement, then PLAYER_STATE_DEATH_END to the end of the record,
// and no swing ran, cause not told apart.
#define MONKEY_EDGE_NET_SKIPS 0x2000000
// 0x1: Monkey_StartEdgeAction_80036CF0 starts the jump (Monkey_StartJump_80035A9C, MONKEY_ACTION_JUMP) on such an edge
// every time MONKEY_FLAG_NODE_WAIT is clear and none of the bits it tests first (0x100, 0x800 with a 0x200 node, 0x20,
// 0x20000, 8, 4, 0x10) is set; Monkey_PushNode_800350A0 sets Monkey.avoidNode to the node left when a jumping monkey
// arrives on such an edge, one of the cases it does so in (from the code). A running monkey also jumps on an edge
// without the bit, at random (10 in 100, with the next node 300 to 800 away, not both nodes flag 1, not in the
// room-0x46 / stage-kind mode; from the code): seen in RAM in Dexter's Island room 0x1A, one monkey jumped twice so
// after Spike was placed by hand about 640 from it (he then fell, slid and was knocked back with no input, causes not
// told apart). Seen in RAM in Jungle River room 0x06: a monkey leaving its waiting node (MONKEY_NODE_WAIT_ZAKO below;
// the zako's status written by hand) took two such edges in a row, in action 4 for 36 VSyncs on each: 21 up then 492
// down in y, 320 in x and 128 in z on the first; 184 up and 200 back down in y, 688 in x and 240 in z on the second (y
// grows down). No input; Spike never hurt.
#define MONKEY_EDGE_JUMP 0x1
// 0x20000: Monkey_StartEdgeAction_80036CF0 starts action 0x35 on such an edge (Monkey_StartEdgeMove35_80035FAC) when
// MONKEY_FLAG_NODE_WAIT is clear and MONKEY_EDGE_HIDDEN_MOVE, the MONKEY_EDGE_FLY start and 0x20 are not tested true
// first;
// Monkey_Think_800412D0 puts a hit-reacting monkey on a MONKEY_EDGE_3D edge with this bit or 0x20 0x100 below the
// edge's height, when it is not jumping, the node it heads for is not MONKEY_NODE_AT_OBJECT and the one it left not
// MONKEY_NODE_ON_ZAKO,
// not in actions 0x1E, 0x20, 0x2F or 0x30, and not in action 0x1A in the room-0x46 / stage-kind mode (from the code).
// Seen in game in TV Tower room 0x43 with the camera held by hand and no input: in action 0x35 a brown figure with a
// yellow middle was under a horizontal brown bar with one or both arms up at it, further along the bar in each shot (in
// RAM x unchanged, z 1234 -> 312 in 226 VSyncs, y within 127). Seen in RAM in another run with no input: two monkeys in
// action 0x35 on such edges for 227 and 312 VSyncs, x unchanged, y within 127 and 171. In a third run (the Stun Club
// put in Spike's hand by hand, Spike placed by hand 150 beside the monkey with his facing written by hand, the right
// stick held up 4 VSyncs, three times 30 VSyncs apart) the first swing's contact (hitKind 0xB for 2 VSyncs) started
// MONKEY_ACTION_HIT_LIGHT, and from the next update its y read 256 lower (-5856 -> -5600); the edge also had
// MONKEY_EDGE_FALL_OFF, and the fall action 0x2F followed 28 VSyncs later (5,894 down in y). Spike fell after each
// placement, then read PLAYER_STATE_FALL for 60 VSyncs and PLAYER_STATE_PIT_FALL to the end of the record, with no
// input after the third swing, causes not told apart. Bit 0x20 (action 0x1A) stays a number.
#define MONKEY_EDGE_HANG 0x20000
// The next five bits, from the code: each has one reader, Monkey_StartEdgeAction_80036CF0, which starts one action on
// such an edge (when MONKEY_FLAG_NODE_WAIT is clear and no bit it tests first is set). None was watched in the game.
// Bits 4, 8, 0x20 and 0x10000 start actions with no name (9, 10, 0x1A, 0x2C) and stay numbers.
// 0x100: Monkey_StartHiddenMove_80035A10, MONKEY_ACTION_HIDDEN_MOVE, the monkey hidden (Monkey_Hide_80036B44).
#define MONKEY_EDGE_HIDDEN_MOVE 0x100
// 0x800: Monkey_StartFly_8003583C, MONKEY_ACTION_FLY, only when the node it leaves has MONKEY_NODE_FLY_START.
#define MONKEY_EDGE_FLY 0x800
// 0x10: Monkey_StartSwim_80035F3C (MONKEY_ACTION_SWIM), or Monkey_StartSwimTurning_80035F74
// (MONKEY_ACTION_SWIM_TURNING) while Monkey.turnSteps is above 0.
#define MONKEY_EDGE_SWIM 0x10
// 0x800000: Monkey_StartDash_800360F8, MONKEY_ACTION_DASH.
#define MONKEY_EDGE_DASH 0x800000
// 0x1000000: Monkey_StartDashBrake_8003614C, MONKEY_ACTION_DASH_BRAKE, only while the action is MONKEY_ACTION_DASH.
#define MONKEY_EDGE_DASH_BRAKE 0x1000000

// MonkeyNode.flags bits; Monkey_EnterNode_80040DB0 acts on most of them when a
// monkey arrives at the node. Bit 0x800 (Mechanism_Signal command 0, which has no name) stays a number, and so does the
// mask 0x1800C. Bit 8 has two names, one per mode of Monkey_StageKind368OrRoom46_80033A0C, because every test of it
// tests the mode too.
// 4: the monkey stops at the node in action 0x42 for param updates (Monkey.nodeWait), with MONKEY_FLAG_NODE_WAIT set
// (from the code). Seen in RAM in Dexter's Island room 0x1A with no input: an alerted monkey arriving at such nodes
// (param 60) stood still in action 0x42 six times, nodeWait 59 on the first row and counted down to 0, 120 VSyncs each
// (the first 118).
#define MONKEY_NODE_WAIT 0x4
// 8 outside the Monkey_StageKind368OrRoom46_80033A0C mode: the monkey waits at the node until the target is nearer
// than param. Monkey_EnterNode_80040DB0 stops it in a random in-place action with MONKEY_FLAG_NODE_WAIT while the
// target is farther; MonkeyAct_InPlace_8003DC9C and Monkey_Think_800412D0 move it on once the target is nearer, the
// same test as the unreferenced Monkey_NodeTriggered_80034A4C's (from the code).
#define MONKEY_NODE_WAIT_UNTIL_NEAR 0x8
// 8 in that mode: Monkey_EnterNode_80040DB0 stops the monkey at the node in in-place action 0x26 (when its hitKind is
// Obj_ContactKind_80039304's kind) or 0x16, with MONKEY_FLAG_NODE_WAIT, calm (from the code).
#define MONKEY_NODE_STOP_IN_PLACE 0x8
// 0x10: Monkey_Think_800412D0 hides the monkey while this node is nodeHistory[1] (from the code).
#define MONKEY_NODE_HIDE 0x10
// 0x20: arriving sets MONKEY_FLAG_HOLD_NODE, arriving at any other node clears it (from the code). Seen in RAM in Urban
// City room 0x35 with no input: set while a calm monkey's last node was such a node, cleared on the row it reached a
// node without the bit.
#define MONKEY_NODE_HOLD 0x20
// 0x100: the node can only be entered as the monkey's goal node (Monkey_CanTakeLink_80037EAC, from the code).
#define MONKEY_NODE_GOAL_ONLY 0x100
// 0x400: the node rides a vertex of a zako's model (param = zako * 100 + bone, param2 the vertex); arriving starts
// action 0x29 (from the code).
#define MONKEY_NODE_ON_ZAKO 0x400
// 0x1000: an alerted monkey arriving gets a speed burst (Monkey.flags2 bit 0) and voice 0x27 (from the code).
#define MONKEY_NODE_SPEED_BURST 0x1000
// 0x2000: after a fall the monkey rejoins the graph at the nearest such node (MonkeyAct_AfterFall_8004004C, from the
// code). Seen in RAM after the room 0x1A fall above: its next node became the nearest of the room's 20 such nodes
// (about 180 away from where it landed) as it took action 8.
#define MONKEY_NODE_FALL_REENTRY 0x2000
// 0x4000, 0x20000, 0x40000: arriving sends Zako_SignalBySpawn_80052CC0(param, ZAKO_SIGNAL_MONKEY_ENTER_NODE),
// Mechanism_Signal_8005B8A0(MECHANISM_SIGNAL_TRIGGER, param) and (MECHANISM_SIGNAL_SHAKE, param) (from the code).
#define MONKEY_NODE_SIGNAL_ZAKO 0x4000
#define MONKEY_NODE_SIGNAL_TRIGGER 0x20000
#define MONKEY_NODE_SIGNAL_SHAKE 0x40000
// 0x10000: the monkey waits at the node on a zako (from the code): Monkey_EnterNode_80040DB0 stops it in action 0 with
// MONKEY_FLAG_NODE_WAIT unless the zako of spawn (nodeHistory[1]'s param / 100) reads status 2;
// MonkeyAct_InPlace_8003DC9C, at such a node, alerts it (Monkey_DecideAlert_80037570) when the zako of spawn param
// reads status 2 or 1 while its action runs (otherwise, one update in 20 at random, it sends that zako
// ZAKO_SIGNAL_MONKEY_IN_PLACE), and when that zako reads 2 once the action has ended. Seen in RAM in Jungle River room
// 0x06 with no input: a monkey (MONKEY_FLAG_HIDDEN set) stood in action 0 at such a node (param 0; spawn 0 is a type
// 0x37 at the node's spot; both read at load) for 198 rows while that zako's monkeySignal read 3 eight times; with the
// zako's status written 2 by hand each time MonkeyAct_InPlace started (from VSync 200 for 20 VSyncs) the monkey was
// alerted (action 3) on row 201 and left the node on 203. In a run where the status was written by hand once per VSync
// instead (the zako's own update clears it every frame, from the code) the monkey stayed on every row. Spike never
// hurt.
#define MONKEY_NODE_WAIT_ZAKO 0x10000
// 0x80000: a calm monkey arriving plays the node animation (actions 0x32-0x34, Monkey_StartNodeAnim_80035938), looping
// param2 % 100 times, the loops counted in Monkey.flags.b[0] (from the code). Seen in RAM in room 0x35 with no input,
// both monkeys already looping (action 0x33) at the first row: one at a node with param2 510 counted its loops up to
// 10 on the row it took action 0x34; one at a node with param2 9999 had counted to 15 with no end when the record ended
// (cut).
// In room 0x3F a monkey's loop at such a node ended on the row after Spike was placed by hand 150 beside it (from the
// code: it loops only while the target is far).
#define MONKEY_NODE_ANIM 0x80000
// The next five bits are named from the code, every reader of the bit read at each site; none was watched in the game.
// 1: the node's x / y / z are an offset from room object param, on its top (Monkey_NodePos_80034F18 adds the object's
// x / z and its y less its sizeY), so the node moves with the object; Monkey_StartEdgeAction_80036CF0's random jump
// of a running monkey is not taken between two such nodes. A load printout of a saved scene of Specter's Factory room
// 0x3B (every monkey slot reading state 0 or 2) has 12 such nodes, on room objects 72 and 73, y offset 0, x and z
// offsets within 448.
#define MONKEY_NODE_ON_OBJECT 0x1
// 0x40: while it is the node the monkey heads for (nodeHistory[0]), the monkey stays at room object param:
// MonkeyAct_InPlace_8003DC9C, when the node it left is not MONKEY_NODE_ON_ZAKO, puts it at that object's x / z (y on
// the ground below it) and, on one of its later paths, restarts its animation instead of choosing a new action,
// Monkey_UpdateDest_80035494 points it at the target instead of the node,
// Monkey_Init_8003A434 starts it in action 0xB (the in-place action) aimed 500 off in x and z, and
// Monkey_Think_800412D0 leaves its height alone.
#define MONKEY_NODE_AT_OBJECT 0x40
// 0x200: the fly start, read only with MONKEY_EDGE_FLY on the edge leaving the node (Monkey_StartEdgeAction_80036CF0).
#define MONKEY_NODE_FLY_START 0x200
// 0x8000: a monkey arriving while the target is nearer than 0x5DC stops in action 0x42 with MONKEY_FLAG_NODE_WAIT
// (Monkey_EnterNode_80040DB0, when the node's MONKEY_NODE_WAIT and 8 tests do not act first);
// MonkeyAct_InPlace_8003DC9C moves it on (a new decision) once the target is 0x5DD or more away, the same test as the
// unreferenced Monkey_NodeTriggered_80034A4C's.
#define MONKEY_NODE_WAIT_WHILE_NEAR 0x8000
// 0x100000: Monkey_IgnoreTargetDir_80032F44 returns 1 while it is the node the monkey heads for, so routing
// (Monkey_StepTowardGoal, Monkey_CheckTurnBack) skips the test of the target's direction.
#define MONKEY_NODE_IGNORE_TARGET_DIR 0x100000


// An entry of Monkey.animTable, 8 bytes per animation id (Anim_SampleTable_80014E54).
typedef struct MonkeyAnim {
    u16 start;                          // animation start frame
    u16 end;                            // animation end frame
    u16 framesPerKey;
    u16 firstKey;
} MonkeyAnim;

typedef struct Monkey {
#ifdef APE_NATIVE
    void *model;                // 0x00  (SkinnedModel.model)
    void *colours;              // (SkinnedModel.colours)
    void *prims;                // (SkinnedModel.prims)
    void *bones;                // (SkinnedModel.bones)
    u8 *verts;                  // (SkinnedModel.verts) — u8* for byte arithmetic in monkey code
    MATRIX *boneMats;           // (SkinnedModel.boneMats)
    uintptr_t animData;         // (SkinnedModel.anim)
#else
    s32 model;              // 0x00 model header (bone count at +4)
    u8 pad04[0xC];          // 0x04 same bytes as the model slots SkinnedModel.bones/colours/prims (Model_Bind_80015AE0,
                            //      Model_DrawWithClut_80017DB4 get this object as its model)
    u8 *verts;              // 0x10 vertex array, 8 bytes per vertex
    MATRIX *boneMats;           // 0x14 MATRIX * per bone
    s32 animData;           // 0x18 animation data (from D_800EC410_game)
#endif
    u8 rootTrans[8];        // 0x1C root-bone translation
    s32 posX;               // 0x24 position (also the start of the collision shape)
    s32 posY;               // 0x28
    s32 posZ;               // 0x2C
    s32 moveX;                  // 0x30 this frame's displacement (shared header, as Player/RCCar); a monkey writes -vel * k during hit actions 5 / 0x41; never read for a monkey (from the code; seen in game written on each update of a Stun Club hit, the value seen was 0)
    s32 moveY;                  // 0x34 a monkey only zeroes it (Monkey_Init); never read for a monkey
    s32 moveZ;                  // 0x38 as moveX
    SVECTOR dirCopy;              // 0x3C Monkey_Think copies dir here on each pass that gets past its early returns (Monkey_Think_800412D0 in monkey.c) and nothing reads it (seen in game)
    s16 radius;                 // 0x44 collision radius (0x40), shape+0x20
    s16 height;                 // 0x46 collision height (0x100); the shape centre is posY - height/2, so -0x100 (actions with info bit 4) hangs the body below the position
    s16 attack;                  // 0x48 the collision shape's attack word (shape+0x24, CollisionShape.attack); a monkey only zeroes it
    s16 collFlags;          // 0x4A CollisionShape.flags: bit 15 = pushes the player / RC car, bit 14 = type-8 attacks ignore it
    s16 collNode;           // 0x4C collision node index (Collision_Set); only collision code reads it
    s16 collLife;               // 0x4E collision-shape life (CollisionShape.life, shape+0x2A): Collision_Set writes 0 for this type-3 body; Monkey_Init zeroes it
    s32 contact;            // 0x50 bits 28-31 kind of object touching, low 12 bits collider index
    u8 pad54[8];            // 0x54 the shared object layout's CollisionShape slots (unk30/floorObj); only
                            //      Game_ResetActors_80010B50's clear of the whole slot touches it; no other access in
                            //      retail or the prototype
    u16 animFrame;          // 0x5C
    s16 animId;                 // 0x5E current animation id (index into animTable)
    SVECTOR dir;            // 0x60 facing direction
    SVECTOR toDest;         // 0x68 direction to dest (0x1000 at spawn)
    SVECTOR vel;            // 0x70 per-frame velocity added to the position
    u8 action;              // 0x78 current action
    u8 alerted;             // 0x79 1 while chasing Spike (the alerted decision sets it, the calm one clears it)
    u8 state;               // 0x7A MONKEY_STATE_*: 0 not yet in the near set, 1 left out of the near set, 2 out of
                            //      play, 3 caught (stays 3 in the game), 4 active
    u8 nearSlot;            // 0x7B slot in D_800E55B0_nearMonkeys
    u8 id;                  // 0x7C monkey id
    s16 animStart;          // 0x7E animation start frame
    s16 screenX;            // 0x80
    s16 screenY;            // 0x82 screen y of the point 0x190 above the position (Monkey_IsOffscreen_80039404)
    SVECTOR angVel;         // 0x84 turn per frame (RotMatrix'd into dir)
    s16 unk8C;              // 0x8C set 0x64 by Monkey_Init_8003A434; nothing reads it
    s16 hp;                     // 0x8E hit points: 1000 at spawn and fly start; -300/-400/-500 per attack hit (power 0x10/0x20/0x30), -200 when flying; removed below 0 in room 0x46, a flying monkey crashes at <= 400
    u16 catchFlash;         // 0x90 state-3 (caught) countdown; only ever set to 1 (Monkey_Init), so a Think in state 3
                            //      would end it, but the caught monkey leaves the near set and its Think does not run
                            //      again (it stays 3 until the room is left); Monkey_Draw's catchFlash % 3 blink never
                            //      runs
    s16 actionTimer;            // 0x92 per-action frame counter: counts up during hit actions 5 / 0x41 (the monkey does not move: a Stun Club hit held posX/posZ for all 30 VSyncs of action 5, seen in game) and the fall (0x2F: y = hopBaseY + 6t^2), counts down the knock-down (0x25: 5 or 40 frames, from the code)
    s16 turnSteps;              // 0x94 frames left applying the per-frame turn in mat to dir
    s16 actionTime;         // 0x96 frame counter of the current action when it is not clip-timed: 0 at the start, the action ends once it
                            //      passes actionLen (seen in game: every monkey jump counted 0 -> actionLen)
    s16 lookTime;               // 0x98 frames left in a look hold (10-29); target checked every 8 frames
    s16 idleWait;               // 0x9A frames of idle (action 1) before the next look
    MATRIX mat;                 // 0x9C per-frame turn step (rotation by +-step about Y, Monkey_PlanTurn), applied to dir while turnSteps > 0
    VECTOR dest;            // 0xBC destination position
    u8 padCC[8];            // 0xCC only Game_ResetActors_80010B50's clear of the whole slot touches it; no other access
                            //      in retail or the prototype
    s8 ignoreTargetCount;       // 0xD4 calls of Monkey_IgnoreTargetDir left (4 after its 3% roll); while > 0 that returns true and Monkey_AttackChance returns attack 7's chance * 100 (other attacks fall off the end with no return value)
    u8 lod;                 // 0xD5 level of detail
    u8 startNodeCount;      // 0xD6 candidate start nodes
    u8 goalGroupCount;      // 0xD7 goal groups in this monkey's table (the -1-terminated rows of goalNodes[id]) (seen in game)
    u8 goalGroup;           // 0xD8 current goal group; the developers' goal debug printf calls it 'grp'
    u8 groupGoalsTaken;      // 0xD9 goals taken from the current group; at groupGoalCount[goalGroup] the group advances
    u8 groupGoalCount[8];    // 0xDA goal nodes in each group: the goal is picked at random among them (seen in game)
    u8 hitCooldown;             // 0xE2 frames an attack hit (contact 0xB) is ignored after a hit or fall (30, 90 for action 0x30)
    u8 hopFrame;            // 0xE3
    s16 hopBaseY;               // 0xE4 hop base height; also the fall start height (posY + 0x80, action 0x2F)
    s16 goalNode;           // 0xE6
    s16 groupPickedMask;      // 0xE8 bit per entry of the current group already picked; cleared when the group advances
    s16 goalAge;                // 0xEA goal-field spread passes since the goal was set (> 0xA8C picks the next goal)
    s16 avoidNode;              // 0xEC node routing must not step back to (the node left by a special edge move; -1 = none)
    s16 spreadCount;            // 0xEE qualifying links the last goal-field spread found (a node with several counts more than once); 1 after a new goal
    s16 popStep;                // 0xF0 hide/show scale step: counts up to 1 while flags.h[1]&3 is 1 (show) or 2 (hide); Monkey_Draw scales the bones while it is <= 0; it starts at 0 (Monkey_Init, Monkey_Hide), so the scale lasts one frame
    u16 nodeHistory[6];     // 0xF2
    VECTOR turnFrom;        // 0x100
    VECTOR turnTo;          // 0x110
    s16 turnLeft;           // 0x120 turn steps left
    s16 turnTotal;          // 0x122
    s16 bodyHitCooldown;        // 0x124 frames (120 after a hit or a fall) in which a contact of kind 3 (a type-3 pushing body) does not count as a hit; Monkey_CheckHit tests it only in action 2, idle/looking, or on a 0x8000 edge
    u16 hitKind;            // 0x126 last hit (8 = net -> caught, 0xB = attack)
    u16 actionLen;          // 0x128 length of the current action in frames (jump duration, 0xC for attacks; see actionTime)
    VECTOR jumpStart;       // 0x12C
    VECTOR jumpVel;         // 0x13C
    s32 lampClut;                // 0x14C helmet-lamp colour as a CLUT offset (+ MonParams.variant, Model_DrawWithClut_80017DB4): LAMP_BLUE 0 calm, LAMP_YELLOW 0x1C0 on guard, LAMP_RED 0x380 alerted
    s16 lampFlash;              // 0x150 lamp flash frames (10 after a colour change or a banana throw)
    s32 unk154;                 // 0x154 reset to -1 together with loopSnd0/loopSnd1 and with flags bit 21 (hit-sound latch); nothing stores a real value
    s16 unk158;                 // 0x158 50-frame countdown started with the hit sound 0x4E (flags bit 21); only counted down
    s32 loopSnd0;           // 0x15C looping-sound handle (sound 0x6050)
    s32 loopSnd1;           // 0x160 looping-sound handle (sound 0x602D)
    u16 pad164;             // 0x164 only Game_ResetActors_80010B50's clear of the whole slot touches it; no other
                            //      access in retail or the prototype
    s16 velDamp;            // 0x166 velocity damping
    s16 shadowSize;         // 0x168
    struct MonkeyAnim *animTable; // 0x16C 8 bytes per animation id: {start, end, framesPerKey, firstKey} (Anim_SampleTable_80014E54)
    s16 animSpan;           // 0x170
    s16 animOfs;            // 0x172
    u16 missileCooldown;        // 0x174 frames before the next missile attack (90 after one)
    s16 linkTargetDot[50];  // 0x176 per link slot i of the current node (i < openLinkCount): XZ dot(to target, to link i)
                            //       (Monkey_ScoreLinks); not per node id: rooms have up to ~200 nodes (Ancient Plain goal node 197,
                            //       seen in game)
    u8 linkBlocked[50];     // 0x1DA per link slot: 1 when link i fails Monkey_CanTakeLink (Monkey_MarkBlockedLinks)
    s32 targetDist;         // 0x20C distance to the chase target (D_800B4DB8_monkeyTarget)
    s32 playerDist;         // 0x210 distance to Spike
    s32 destDist;               // 0x214 XZ distance to dest (seen in game)
    s32 destDist3D;             // 0x218 3D distance to dest (Vec_Distance), next to the XZ destDist (seen in game)
    s32 targetAngle;        // 0x21C angle from facing to the target
    s16 speed;                  // 0x220 current move speed (200 at spawn; 50 while jumping); arrival radius
    s8 shotsLeft;               // 0x222 attack repeats left (slot count x MON PRM count); the attack action ends at <= 0
    s16 edgeA;              // 0x224 current edge (node pair)
    s16 edgeB;              // 0x226
    u32 edgeFlags;          // 0x228 from D_800B4DDC_monkeyEdges
    u16 nodeWait;               // 0x22C frames to wait at a flag-4 node (action 0x42), from the node's +0x10
    u8 climbDir;                // 0x22E current edge is near-vertical: 0 no, 1 climbing up, 2 climbing down (y grows downward)
    s32 flyTime;                // 0x230 frames since the fly started (hidden < 30, climbing < 240, hittable > 240)
    s32 flyCenterX;             // 0x234 fly circle centre (the start node's position)
    s32 flyCenterY;             // 0x238 written only (the fly paths use X and Z)
    s32 flyCenterZ;             // 0x23C
    s16 flyRadius;              // 0x240 fly circle radius, from the edge parameter
    s16 nodeAnim;               // 0x242 animation id for the node animation (actions 0x32-0x34), +1 per phase
    s16 nodeAnimEndless;                 // 0x244 node +0x12 / 100; when >= nodeAnimLoops the loop never ends while the target is far
    s16 nodeAnimLoops;          // 0x246 loops of the node animation (node +0x12 % 100), counted in flags.b[0]
    union {
        u32 w;              // bit 30: Monkey_Hide_80036B44's flag (it also turns collision off); func_80036B98 clears it and
                            // turns collision back on; while set Monkey_Think skips its collision-on and hit checks.
                            // bit 31: the first 30 frames of a fly (Monkey_StartFly_8003583C, MonkeyAct_Fly_8003CDA4);
                            // while set Monkeys_UpdateNear_80042B88 skips the monkey's near-monkey update
        u16 h[2];
        u8 b[4];            // b[0] node-animation loop count (from the code), b[1] lost-sight count (seen in game:
                            // counts to Monkey_LostSightLimit during an alerted search, then 0).
                            // One union because the flag bits (>= 0x10000) are read and written as the whole word
    } flags;                // 0x248

    u32 flags2;                 // 0x24C bit 0 speed burst (set at a flag-0x1000 node while alerted, decays over actionLen), bit 1 registered with collision, bit 2 fly with flyChaseMode != 1 (random points around the fly centre; holds the action-0x1E speed at 0x168)
} Monkey;

// One node of the monkey route graph: an entry of D_800B4DC0_monkeyNodes
// (0x18 bytes, D_800B4DD8_monkeyNodeCount of them). Monkeys_InitRoom_800395AC
// points the table at the room's route block + 0x488 and fills in the link
// list pointers.
typedef struct MonkeyNode {
    u32 flags;              // 0x00 arrival triggers and routing rules (MONKEY_NODE_*)
    s16 x;                  // 0x04 position (an offset from the room object with flag 1)
    s16 y;                  // 0x06
    s16 z;                  // 0x08
    u8 linkCount;           // 0x0A entries in links
    u8 openLinkCount;       // 0x0B links with bit 0x4000 (the ones Monkey_NodeLink counts and the pickers roll over)
    u16 *links;             // 0x0C node index in the low 14 bits, 0x4000 = can be taken; sorted by node index
    s16 param;              // 0x10 flag-dependent: wait frames, trigger distance, room object, zako spawn (x100 with 0x400/0x10000), mechanism id, node animation (anim*100 + dir)
    u16 param2;             // 0x12 second parameter: zako vertex (flag 0x400); with flag 0x80000 two counts, /100 and %100 (Monkey.nodeAnimEndless, nodeAnimLoops)
    u8 goalField[4];        // 0x14 goal-routing field, one byte per near slot (Monkey.nearSlot)
} MonkeyNode;

// One attack slot of a MON PRM set (see D_800AEC94_monkeyAttackSlots for the
// action and weapon behind each slot).
typedef struct MonAttack {
    u16 count;              // 0x00 0 = slot off; times the slot's repeat count gives Monkey.shotsLeft
    u16 chance;             // 0x02 percent per roll (Monkey_AttackChance)
    s16 minDist;            // 0x04 target distance range the attack fires in
    s16 maxDist;            // 0x06
} MonAttack;

// A "MON PRM" parameter set: an entry of D_800B4DB0_monParams (0x88 bytes,
// indexed by Monkey.id), which points at the room monkey data + 0x2A. The names
// are the developer's labels from the MON PRM debug window
// (DebugMenu_SetupMonParams_80043110) where it binds the field.
typedef struct MonParams {
    u16 variant;            // 0x00 0/0x40/0xC0/0x140: CLUT offset (added to lampClut in Monkey_Draw_80039EF4), voice set and attached model (>> 6)
    s16 speed1;             // 0x02 "Speed1": move speed (Monkey_UpdateSpeed; both speeds 0 = a monkey that stays in place)
    s16 speed2;             // 0x04 "Speed2": move speed, most Monkey_UpdateSpeed cases; 0 = no foot effects, no walk animation for actions 3/8
    s16 unk06;              // 0x06 file data: no code reads it, in retail or the prototype
    s16 idleChance;         // 0x08 percent chance of idling after a look (Monkey_DecideCalm)
    s16 idleTime;           // 0x0A idle length base (Monkey_StartIdle: idleWait = 2t - (2 * rand) % t)
    s16 sight[8];           // 0x0C sight distance per target posture: "TO-MEI" "RUN" "WALK" "SEISHI" "HAI+FURI" "HAI" "FUSE" "MARU"
    s16 radarStats;         // 0x1C radar card digits: level*1000 + speed*100 + attack*10 + alert
    MonAttack attacks[8];   // 0x1E "Mgun" "Missile" "Banana" "Coconut" "Stone", two unlabelled, "Scratch"
    char radarName[12];     // 0x5E name shown on the radar card
    char radarText[30];     // 0x6A text line at the bottom of the radar card
} MonParams;

// Per-action info: D_800AEA20_monkeyActionInfo[Monkey.action], 8 bytes each (0x218 bytes, 67
// entries, up to D_800AEC38_monkeyIdDebug).
typedef struct MonkeyActionInfo {
    s32 anim;               // 0x00 animation clip for the action (Monkey_AnimId_80032EA4)
    u32 flags;              // 0x04 bits 0-1 hit response, MONKEY_ACTINFO_HIT_MASK (1 = a hit sets action 0x40,
                            //      2+ = damage + Monkey_TakeHit);
                            //      bit 2 ends when the clip ends; bit 3 attack; bit 4 body below the position
                            //      (height -0x100); bit 5 collision registered; bit 6 can react to Spike
} MonkeyActionInfo;

// The hit-response field of MonkeyActionInfo.flags, from the code: its one reader, Monkey_Think_800412D0, takes 0 as
// no response to the hit, 1 as the light hit action alone and 2 or more as damage with Monkey_TakeHit_80035BF0. The
// values stay numbers.
#define MONKEY_ACTINFO_HIT_MASK 3

// One attack slot: D_800AEC94_monkeyAttackSlots[8], 8 bytes each.
// MonParams.attacks[slot] holds the per-monkey count, chance and range of the same slot.
typedef struct MonkeyAttackSlot {
    u8 repeat;              // 0x00 times attacks[slot].count gives Monkey.shotsLeft (Monkey_TryAttack_8003712C)
    u8 action;              // 0x01 Monkey.action the attack starts (Monkey_TryAttack_8003712C)
    s16 model;              // 0x02 D_800F46F0_monkeyAttachModels index Monkey_Draw_80039EF4 draws while attacks[slot].count != 0, -1 = none
    u32 classes;            // 0x04 bit 0 stand (Monkey_PickAttack_800373AC), bit 1 run (Monkey_PickRunAttack_80037440), bit 2 fly (Monkey_PickFlyAttack_800374D8)
} MonkeyAttackSlot;

// src/game/monkeys/monkey.c
#ifndef DECLARES_Monkey_CaughtVariant_80032E78
extern u16 Monkey_CaughtVariant_80032E78(void);
#endif
extern s32 Monkeys_ClearSavedStates_8003319C(void);
extern void Monkeys_SaveStates_800334E8(void);
extern void Monkeys_InitRoom_800395AC(void);
extern s32 Monkeys_Update_80042E38(void);

// Globals other files use too. One defined in C is defined in the file that owns it; the rest live in the image's disassembly.
#ifndef DECLARES_D_800AEC46_aliveMonkeys
extern s16 D_800AEC46_aliveMonkeys;
#endif
extern u8 D_800AECD8_variantAttachModel[];
extern MonParams *D_800B4DB0_monParams;
extern Monkey D_800E55C0_monkeys[8];
extern GadgetModel D_800F46F0_monkeyAttachModels[16];

#endif
