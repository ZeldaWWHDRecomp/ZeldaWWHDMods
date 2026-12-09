/* SPDX-License-Identifier: MPL-2.0
 * mod.c: the sky island and the Rime Observatory in one translation unit (made by merge_tu.py; the units are the files below). */
#include "wwhd_guest.h"
#include "wwhd/functions.h"
#include "wwhd/bindings.h"
#include "wwhd/data.h"
#include "wwhd/actor.h"
#include "wwhd/pose.h"
/* headers the units share, once, before any unit renames a name they use */
#include "ophion_body.h"
#include "ophion_fx.h"
/* ---- unit isle: isle.c ---- */
#define flight isle__flight
#define om_track_blocks isle__om_track_blocks
#define om_track_frames isle__om_track_frames
#define om_track_last isle__om_track_last
#define om_track_loop isle__om_track_loop
#define om_track_offset isle__om_track_offset
#define place isle__place
#define put isle__put
#define rc_c isle__rc_c
#define rc_chunk isle__rc_chunk
#define rc_ctx isle__rc_ctx
#define rc_cum isle__rc_cum
#define rc_dct4 isle__rc_dct4
#define rc_dec isle__rc_dec
#define rc_edge isle__rc_edge
#define rc_flat isle__rc_flat
#define rc_frame isle__rc_frame
#define rc_ft isle__rc_ft
#define rc_init isle__rc_init
#define rc_open isle__rc_open
#define rc_pow isle__rc_pow
#define rc_q isle__rc_q
#define rc_ready isle__rc_ready
#define rc_sin isle__rc_sin
#define rc_sinp isle__rc_sinp
#define rc_step isle__rc_step
#define rc_step_cum isle__rc_step_cum
#define rc_sym isle__rc_sym
#define rc_t isle__rc_t
#define rc_tw isle__rc_tw
#define rc_w2 isle__rc_w2
#define rc_win isle__rc_win
#define rc_z isle__rc_z
#define say_i isle__say_i
#include "isle.c"
#undef flight
#undef om_track_blocks
#undef om_track_frames
#undef om_track_last
#undef om_track_loop
#undef om_track_offset
#undef place
#undef put
#undef rc_c
#undef rc_chunk
#undef rc_ctx
#undef rc_cum
#undef rc_dct4
#undef rc_dec
#undef rc_edge
#undef rc_flat
#undef rc_frame
#undef rc_ft
#undef rc_init
#undef rc_open
#undef rc_pow
#undef rc_q
#undef rc_ready
#undef rc_sin
#undef rc_sinp
#undef rc_step
#undef rc_step_cum
#undef rc_sym
#undef rc_t
#undef rc_tw
#undef rc_w2
#undef rc_win
#undef rc_z
#undef say_i
/* ---- unit rime: rime.c ---- */
#define sqrt_f rime__sqrt_f
#define streq rime__streq
#include "rime.c"
#undef sqrt_f
#undef streq
#undef SW_SPH_C
/* ---- unit rime_lw: rime_lampwarden.c ---- */
#define FX_SPARKS rime_lw__FX_SPARKS
#define LAMPS rime_lw__LAMPS
#define LOOK_P1 rime_lw__LOOK_P1
#define LOOK_P2 rime_lw__LOOK_P2
#define LOOK_WON rime_lw__LOOK_WON
#define Look rime_lw__Look
#define OM_BED rime_lw__OM_BED
#define OM_ENTRANCE rime_lw__OM_ENTRANCE
#define OM_IDLE rime_lw__OM_IDLE
#define OM_MAIN rime_lw__OM_MAIN
#define OM_PHASE2 rime_lw__OM_PHASE2
#define OM_PHASE3 rime_lw__OM_PHASE3
#define OM_REST rime_lw__OM_REST
#define OM_VICTORY rime_lw__OM_VICTORY
#define PointLight rime_lw__PointLight
#define card_line rime_lw__card_line
#define choose rime_lw__choose
#define ease rime_lw__ease
#define event_running rime_lw__event_running
#define flash_apply rime_lw__flash_apply
#define flight rime_lw__flight
#define frame_of rime_lw__frame_of
#define fx rime_lw__fx
#define hit_stop rime_lw__hit_stop
#define link_actor rime_lw__link_actor
#define link_aiming rime_lw__link_aiming
#define link_life rime_lw__link_life
#define link_put rime_lw__link_put
#define look_apply rime_lw__look_apply
#define om_acc rime_lw__om_acc
#define om_all_out rime_lw__om_all_out
#define om_bed rime_lw__om_bed
#define om_busy rime_lw__om_busy
#define om_capacity rime_lw__om_capacity
#define om_change rime_lw__om_change
#define om_conduct rime_lw__om_conduct
#define om_cue rime_lw__om_cue
#define om_cue_of rime_lw__om_cue_of
#define om_decode rime_lw__om_decode
#define om_duck rime_lw__om_duck
#define om_entrance rime_lw__om_entrance
#define om_epoch rime_lw__om_epoch
#define om_fan_on rime_lw__om_fan_on
#define om_fan_plays rime_lw__om_fan_plays
#define om_fan_start rime_lw__om_fan_start
#define om_fan_wait rime_lw__om_fan_wait
#define om_fanfare rime_lw__om_fanfare
#define om_feed rime_lw__om_feed
#define om_frames_out rime_lw__om_frames_out
#define om_g_self rime_lw__om_g_self
#define om_game_fanfare rime_lw__om_game_fanfare
#define om_half_beat rime_lw__om_half_beat
#define om_has_main rime_lw__om_has_main
#define om_idle_steps rime_lw__om_idle_steps
#define om_in_round rime_lw__om_in_round
#define om_lantern rime_lw__om_lantern
#define om_last_vol rime_lw__om_last_vol
#define om_log rime_lw__om_log
#define om_log_int rime_lw__om_log_int
#define om_logging rime_lw__om_logging
#define om_loop_track rime_lw__om_loop_track
#define om_main rime_lw__om_main
#define om_mix rime_lw__om_mix
#define om_new_stage rime_lw__om_new_stage
#define om_out rime_lw__om_out
#define om_out_left rime_lw__om_out_left
#define om_out_pos rime_lw__om_out_pos
#define om_phase2 rime_lw__om_phase2
#define om_phase3 rime_lw__om_phase3
#define om_play rime_lw__om_play
#define om_quiet rime_lw__om_quiet
#define om_render rime_lw__om_render
#define om_rest rime_lw__om_rest
#define om_room rime_lw__om_room
#define om_room_and_us rime_lw__om_room_and_us
#define om_room_keep rime_lw__om_room_keep
#define om_room_off rime_lw__om_room_off
#define om_round rime_lw__om_round
#define om_round_track rime_lw__om_round_track
#define om_scene rime_lw__om_scene
#define om_source rime_lw__om_source
#define om_src rime_lw__om_src
#define om_start rime_lw__om_start
#define om_state rime_lw__om_state
#define om_step rime_lw__om_step
#define om_stop rime_lw__om_stop
#define om_stream rime_lw__om_stream
#define om_stun rime_lw__om_stun
#define om_stun_track rime_lw__om_stun_track
#define om_stun_voice rime_lw__om_stun_voice
#define om_stun_want rime_lw__om_stun_want
#define om_stunned rime_lw__om_stunned
#define om_to rime_lw__om_to
#define om_track_blocks rime_lw__om_track_blocks
#define om_track_frames rime_lw__om_track_frames
#define om_track_last rime_lw__om_track_last
#define om_track_loop rime_lw__om_track_loop
#define om_track_offset rime_lw__om_track_offset
#define om_up rime_lw__om_up
#define om_v rime_lw__om_v
#define om_victory rime_lw__om_victory
#define om_voice rime_lw__om_voice
#define om_wraps rime_lw__om_wraps
#define place rime_lw__place
#define play rime_lw__play
#define put_at rime_lw__put_at
#define put_turn rime_lw__put_turn
#define rc_c rime_lw__rc_c
#define rc_chunk rime_lw__rc_chunk
#define rc_ctx rime_lw__rc_ctx
#define rc_cum rime_lw__rc_cum
#define rc_dct4 rime_lw__rc_dct4
#define rc_dec rime_lw__rc_dec
#define rc_edge rime_lw__rc_edge
#define rc_flat rime_lw__rc_flat
#define rc_frame rime_lw__rc_frame
#define rc_ft rime_lw__rc_ft
#define rc_init rime_lw__rc_init
#define rc_open rime_lw__rc_open
#define rc_pow rime_lw__rc_pow
#define rc_q rime_lw__rc_q
#define rc_ready rime_lw__rc_ready
#define rc_sin rime_lw__rc_sin
#define rc_sinp rime_lw__rc_sinp
#define rc_step rime_lw__rc_step
#define rc_step_cum rime_lw__rc_step_cum
#define rc_sym rime_lw__rc_sym
#define rc_t rime_lw__rc_t
#define rc_tw rime_lw__rc_tw
#define rc_w2 rime_lw__rc_w2
#define rc_win rime_lw__rc_win
#define rc_z rime_lw__rc_z
#define registered rime_lw__registered
#define save_info rime_lw__save_info
#define say_i rime_lw__say_i
#define se_at rime_lw__se_at
#define sfx_at rime_lw__sfx_at
#define sfx_play rime_lw__sfx_play
#define shake rime_lw__shake
#define show rime_lw__show
#define sine rime_lw__sine
#define splash rime_lw__splash
#define sqrt_f rime_lw__sqrt_f
#define streq rime_lw__streq
#define sw_on rime_lw__sw_on
#define sw_set rime_lw__sw_set
#define wrap rime_lw__wrap
#define zones rime_lw__zones
#include "rime_lampwarden.c"
#undef FX_SPARKS
#undef LAMPS
#undef LOOK_P1
#undef LOOK_P2
#undef LOOK_WON
#undef Look
#undef OM_BED
#undef OM_ENTRANCE
#undef OM_IDLE
#undef OM_MAIN
#undef OM_PHASE2
#undef OM_PHASE3
#undef OM_REST
#undef OM_VICTORY
#undef PointLight
#undef card_line
#undef choose
#undef ease
#undef event_running
#undef flash_apply
#undef flight
#undef frame_of
#undef fx
#undef hit_stop
#undef link_actor
#undef link_aiming
#undef link_life
#undef link_put
#undef look_apply
#undef om_acc
#undef om_all_out
#undef om_bed
#undef om_busy
#undef om_capacity
#undef om_change
#undef om_conduct
#undef om_cue
#undef om_cue_of
#undef om_decode
#undef om_duck
#undef om_entrance
#undef om_epoch
#undef om_fan_on
#undef om_fan_plays
#undef om_fan_start
#undef om_fan_wait
#undef om_fanfare
#undef om_feed
#undef om_frames_out
#undef om_g_self
#undef om_game_fanfare
#undef om_half_beat
#undef om_has_main
#undef om_idle_steps
#undef om_in_round
#undef om_lantern
#undef om_last_vol
#undef om_log
#undef om_log_int
#undef om_logging
#undef om_loop_track
#undef om_main
#undef om_mix
#undef om_new_stage
#undef om_out
#undef om_out_left
#undef om_out_pos
#undef om_phase2
#undef om_phase3
#undef om_play
#undef om_quiet
#undef om_render
#undef om_rest
#undef om_room
#undef om_room_and_us
#undef om_room_keep
#undef om_room_off
#undef om_round
#undef om_round_track
#undef om_scene
#undef om_source
#undef om_src
#undef om_start
#undef om_state
#undef om_step
#undef om_stop
#undef om_stream
#undef om_stun
#undef om_stun_track
#undef om_stun_voice
#undef om_stun_want
#undef om_stunned
#undef om_to
#undef om_track_blocks
#undef om_track_frames
#undef om_track_last
#undef om_track_loop
#undef om_track_offset
#undef om_up
#undef om_v
#undef om_victory
#undef om_voice
#undef om_wraps
#undef place
#undef play
#undef put_at
#undef put_turn
#undef rc_c
#undef rc_chunk
#undef rc_ctx
#undef rc_cum
#undef rc_dct4
#undef rc_dec
#undef rc_edge
#undef rc_flat
#undef rc_frame
#undef rc_ft
#undef rc_init
#undef rc_open
#undef rc_pow
#undef rc_q
#undef rc_ready
#undef rc_sin
#undef rc_sinp
#undef rc_step
#undef rc_step_cum
#undef rc_sym
#undef rc_t
#undef rc_tw
#undef rc_w2
#undef rc_win
#undef rc_z
#undef registered
#undef save_info
#undef say_i
#undef se_at
#undef sfx_at
#undef sfx_play
#undef shake
#undef show
#undef sine
#undef splash
#undef sqrt_f
#undef streq
#undef sw_on
#undef sw_set
#undef wrap
#undef zones
#undef OM_CHANGE2_BLOCKS
#undef OM_CHANGE3_BLOCKS
#undef OM_DATA
#undef OM_DATA_BYTES
#undef OM_ENTRANCE_BLOCKS
#undef OM_FANFARE_BLOCKS
#undef OM_HALF1
#undef OM_HALF2
#undef OM_HALF3
#undef OM_LANTERN_BLOCKS
#undef OM_LEVEL
#undef OM_TAG
#undef OM_T_BED
#undef OM_T_CHANGE2
#undef OM_T_CHANGE3
#undef OM_T_ENTRANCE
#undef OM_T_LANTERN
#undef OM_T_ROUND1
#undef OM_T_ROUND2
#undef OM_T_ROUND3
#undef OM_T_STUN1
#undef OM_T_STUN2
#undef OM_T_STUN3
#undef OM_T_VICTORY
#undef ROOM
#undef STRIKES
#undef WATER_Y
/* ---- unit rime_oph: rime_ophion.c ---- */
#define LAMPS rime_oph__LAMPS
#define LOOK_P1 rime_oph__LOOK_P1
#define LOOK_P2 rime_oph__LOOK_P2
#define LOOK_WON rime_oph__LOOK_WON
#define Look rime_oph__Look
#define OM_BED rime_oph__OM_BED
#define OM_ENTRANCE rime_oph__OM_ENTRANCE
#define OM_IDLE rime_oph__OM_IDLE
#define OM_MAIN rime_oph__OM_MAIN
#define OM_PHASE2 rime_oph__OM_PHASE2
#define OM_PHASE3 rime_oph__OM_PHASE3
#define OM_REST rime_oph__OM_REST
#define OM_VICTORY rime_oph__OM_VICTORY
#define PointLight rime_oph__PointLight
#define breath_step rime_oph__breath_step
#define card_line rime_oph__card_line
#define choose rime_oph__choose
#define event_running rime_oph__event_running
#define flash_apply rime_oph__flash_apply
#define frame_of rime_oph__frame_of
#define fx rime_oph__fx
#define hit_stop rime_oph__hit_stop
#define link_actor rime_oph__link_actor
#define link_aiming rime_oph__link_aiming
#define link_life rime_oph__link_life
#define link_put rime_oph__link_put
#define look_apply rime_oph__look_apply
#define om_acc rime_oph__om_acc
#define om_all_out rime_oph__om_all_out
#define om_bed rime_oph__om_bed
#define om_busy rime_oph__om_busy
#define om_capacity rime_oph__om_capacity
#define om_change rime_oph__om_change
#define om_conduct rime_oph__om_conduct
#define om_cue rime_oph__om_cue
#define om_cue_of rime_oph__om_cue_of
#define om_decode rime_oph__om_decode
#define om_duck rime_oph__om_duck
#define om_entrance rime_oph__om_entrance
#define om_epoch rime_oph__om_epoch
#define om_fan_on rime_oph__om_fan_on
#define om_fan_plays rime_oph__om_fan_plays
#define om_fan_start rime_oph__om_fan_start
#define om_fan_wait rime_oph__om_fan_wait
#define om_fanfare rime_oph__om_fanfare
#define om_feed rime_oph__om_feed
#define om_frames_out rime_oph__om_frames_out
#define om_g_self rime_oph__om_g_self
#define om_game_fanfare rime_oph__om_game_fanfare
#define om_half_beat rime_oph__om_half_beat
#define om_has_main rime_oph__om_has_main
#define om_idle_steps rime_oph__om_idle_steps
#define om_in_round rime_oph__om_in_round
#define om_lantern rime_oph__om_lantern
#define om_last_vol rime_oph__om_last_vol
#define om_log rime_oph__om_log
#define om_log_int rime_oph__om_log_int
#define om_logging rime_oph__om_logging
#define om_loop_track rime_oph__om_loop_track
#define om_main rime_oph__om_main
#define om_mix rime_oph__om_mix
#define om_new_stage rime_oph__om_new_stage
#define om_out rime_oph__om_out
#define om_out_left rime_oph__om_out_left
#define om_out_pos rime_oph__om_out_pos
#define om_phase2 rime_oph__om_phase2
#define om_phase3 rime_oph__om_phase3
#define om_play rime_oph__om_play
#define om_quiet rime_oph__om_quiet
#define om_render rime_oph__om_render
#define om_rest rime_oph__om_rest
#define om_room rime_oph__om_room
#define om_room_and_us rime_oph__om_room_and_us
#define om_room_keep rime_oph__om_room_keep
#define om_room_off rime_oph__om_room_off
#define om_round rime_oph__om_round
#define om_round_track rime_oph__om_round_track
#define om_scene rime_oph__om_scene
#define om_source rime_oph__om_source
#define om_src rime_oph__om_src
#define om_start rime_oph__om_start
#define om_state rime_oph__om_state
#define om_step rime_oph__om_step
#define om_stop rime_oph__om_stop
#define om_stream rime_oph__om_stream
#define om_stun rime_oph__om_stun
#define om_stun_track rime_oph__om_stun_track
#define om_stun_voice rime_oph__om_stun_voice
#define om_stun_want rime_oph__om_stun_want
#define om_stunned rime_oph__om_stunned
#define om_to rime_oph__om_to
#define om_track_blocks rime_oph__om_track_blocks
#define om_track_frames rime_oph__om_track_frames
#define om_track_last rime_oph__om_track_last
#define om_track_loop rime_oph__om_track_loop
#define om_track_offset rime_oph__om_track_offset
#define om_up rime_oph__om_up
#define om_v rime_oph__om_v
#define om_victory rime_oph__om_victory
#define om_voice rime_oph__om_voice
#define om_wraps rime_oph__om_wraps
#define place rime_oph__place
#define play rime_oph__play
#define put_at rime_oph__put_at
#define put_turn rime_oph__put_turn
#define rc_c rime_oph__rc_c
#define rc_chunk rime_oph__rc_chunk
#define rc_ctx rime_oph__rc_ctx
#define rc_cum rime_oph__rc_cum
#define rc_dct4 rime_oph__rc_dct4
#define rc_dec rime_oph__rc_dec
#define rc_edge rime_oph__rc_edge
#define rc_flat rime_oph__rc_flat
#define rc_frame rime_oph__rc_frame
#define rc_ft rime_oph__rc_ft
#define rc_init rime_oph__rc_init
#define rc_open rime_oph__rc_open
#define rc_pow rime_oph__rc_pow
#define rc_q rime_oph__rc_q
#define rc_ready rime_oph__rc_ready
#define rc_sin rime_oph__rc_sin
#define rc_sinp rime_oph__rc_sinp
#define rc_step rime_oph__rc_step
#define rc_step_cum rime_oph__rc_step_cum
#define rc_sym rime_oph__rc_sym
#define rc_t rime_oph__rc_t
#define rc_tw rime_oph__rc_tw
#define rc_w2 rime_oph__rc_w2
#define rc_win rime_oph__rc_win
#define rc_z rime_oph__rc_z
#define registered rime_oph__registered
#define save_info rime_oph__save_info
#define se_at rime_oph__se_at
#define sfx_at rime_oph__sfx_at
#define sfx_play rime_oph__sfx_play
#define shake rime_oph__shake
#define sine rime_oph__sine
#define splash rime_oph__splash
#define sqrt_f rime_oph__sqrt_f
#define sw_on rime_oph__sw_on
#define sw_set rime_oph__sw_set
#define water_step rime_oph__water_step
#define wrap rime_oph__wrap
#define zones rime_oph__zones
#include "rime_ophion.c"
#undef LAMPS
#undef LOOK_P1
#undef LOOK_P2
#undef LOOK_WON
#undef Look
#undef OM_BED
#undef OM_ENTRANCE
#undef OM_IDLE
#undef OM_MAIN
#undef OM_PHASE2
#undef OM_PHASE3
#undef OM_REST
#undef OM_VICTORY
#undef PointLight
#undef breath_step
#undef card_line
#undef choose
#undef event_running
#undef flash_apply
#undef frame_of
#undef fx
#undef hit_stop
#undef link_actor
#undef link_aiming
#undef link_life
#undef link_put
#undef look_apply
#undef om_acc
#undef om_all_out
#undef om_bed
#undef om_busy
#undef om_capacity
#undef om_change
#undef om_conduct
#undef om_cue
#undef om_cue_of
#undef om_decode
#undef om_duck
#undef om_entrance
#undef om_epoch
#undef om_fan_on
#undef om_fan_plays
#undef om_fan_start
#undef om_fan_wait
#undef om_fanfare
#undef om_feed
#undef om_frames_out
#undef om_g_self
#undef om_game_fanfare
#undef om_half_beat
#undef om_has_main
#undef om_idle_steps
#undef om_in_round
#undef om_lantern
#undef om_last_vol
#undef om_log
#undef om_log_int
#undef om_logging
#undef om_loop_track
#undef om_main
#undef om_mix
#undef om_new_stage
#undef om_out
#undef om_out_left
#undef om_out_pos
#undef om_phase2
#undef om_phase3
#undef om_play
#undef om_quiet
#undef om_render
#undef om_rest
#undef om_room
#undef om_room_and_us
#undef om_room_keep
#undef om_room_off
#undef om_round
#undef om_round_track
#undef om_scene
#undef om_source
#undef om_src
#undef om_start
#undef om_state
#undef om_step
#undef om_stop
#undef om_stream
#undef om_stun
#undef om_stun_track
#undef om_stun_voice
#undef om_stun_want
#undef om_stunned
#undef om_to
#undef om_track_blocks
#undef om_track_frames
#undef om_track_last
#undef om_track_loop
#undef om_track_offset
#undef om_up
#undef om_v
#undef om_victory
#undef om_voice
#undef om_wraps
#undef place
#undef play
#undef put_at
#undef put_turn
#undef rc_c
#undef rc_chunk
#undef rc_ctx
#undef rc_cum
#undef rc_dct4
#undef rc_dec
#undef rc_edge
#undef rc_flat
#undef rc_frame
#undef rc_ft
#undef rc_init
#undef rc_open
#undef rc_pow
#undef rc_q
#undef rc_ready
#undef rc_sin
#undef rc_sinp
#undef rc_step
#undef rc_step_cum
#undef rc_sym
#undef rc_t
#undef rc_tw
#undef rc_w2
#undef rc_win
#undef rc_z
#undef registered
#undef save_info
#undef se_at
#undef sfx_at
#undef sfx_play
#undef shake
#undef sine
#undef splash
#undef sqrt_f
#undef sw_on
#undef sw_set
#undef water_step
#undef wrap
#undef zones
#undef OM_CHANGE2_BLOCKS
#undef OM_CHANGE3_BLOCKS
#undef OM_DATA
#undef OM_DATA_BYTES
#undef OM_ENTRANCE_BLOCKS
#undef OM_FANFARE_BLOCKS
#undef OM_HALF1
#undef OM_HALF2
#undef OM_HALF3
#undef OM_LANTERN_BLOCKS
#undef OM_LEVEL
#undef OM_TAG
#undef OM_T_BED
#undef OM_T_CHANGE2
#undef OM_T_CHANGE3
#undef OM_T_ENTRANCE
#undef OM_T_LANTERN
#undef OM_T_ROUND1
#undef OM_T_ROUND2
#undef OM_T_ROUND3
#undef OM_T_STUN1
#undef OM_T_STUN2
#undef OM_T_STUN3
#undef OM_T_VICTORY
#undef ROOM
#undef STRIKES
#undef SW_SPH_C
#undef WATER_Y
/* ---- unit rime_ophb: rime_ophion_body.c ---- */
#define ease rime_ophb__ease
#include "rime_ophion_body.c"
#undef ease
/* ---- unit rime_ophfx: rime_ophion_fx.c ---- */
#define breath_step rime_ophfx__breath_step
#define put rime_ophfx__put
#define show rime_ophfx__show
#define water_step rime_ophfx__water_step
#include "rime_ophion_fx.c"
#undef breath_step
#undef put
#undef show
#undef water_step
