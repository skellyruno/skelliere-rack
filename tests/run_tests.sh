#!/bin/sh
# Host-free DSP tests. Only a C++17 compiler is needed; no JUCE.
set -eu
cd "$(dirname "$0")/.."
test_dir="$(mktemp -d "${TMPDIR:-/tmp}/skelliere-dsp-test.XXXXXXXX")"
trap 'rm -rf "$test_dir"' EXIT HUP INT TERM
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Werror tests/test_rack_capture_args.cpp -o "$test_dir/rack-capture-args"
"$test_dir/rack-capture-args"
"${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -ffp-contract=off -c Source/SharedSkellay/Delay.cpp -o "$test_dir/SkellayDelay.o"
for f in ConsoleEG VocalPitch VoiceShiftCore; do
  "${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -ISource/Recovered -c "Source/Recovered/$f.cpp" -o "$test_dir/$f.o"
done
for source in tests/test_skellay_history.cpp tests/test_skellay_rack.cpp tests/test_tune_inplace.cpp tests/test_doubler_handoff.cpp tests/test_opto_duration.cpp tests/test_corrected_dope.cpp tests/test_echo_direction.cpp tests/test_multiband_key.cpp tests/test_key_suggestion.cpp tests/test_delay_window.cpp tests/test_shared_fdn.cpp tests/test_detail_dynamics.cpp tests/test_spectral_key.cpp tests/test_extended_key.cpp tests/test_resonance_precision.cpp tests/test_compressor_profiles.cpp tests/test_external_key.cpp tests/test_crypt_spectrum.cpp tests/test_hot_path_continuity.cpp tests/test_vocal_character.cpp tests/test_typed_control.cpp tests/test_lookahead_limiter.cpp tests/test_crypt_blend.cpp tests/test_crypt_level_probe.cpp tests/test_quad_response.cpp tests/test_recording_gate.cpp tests/test_recording_level_learn.cpp tests/test_recording_calibration.cpp tests/test_identity_signal.cpp tests/test_coffin_geometry.cpp tests/test_empty_slot_motion.cpp tests/test_hybrid_room.cpp tests/test_hybrid_rack_reverb.cpp tests/test_output_peak_guard.cpp tests/test_native_epoch_line.cpp tests/test_slot_delay_arena.cpp tests/test_exciter_residual_meter.cpp tests/test_advanced_quality.cpp tests/test_delay_render_transition.cpp tests/test_dsp.cpp tests/test_tune_humanize.cpp tests/test_fet_detune.cpp tests/test_fet_color.cpp tests/test_aligned_tape.cpp tests/test_smart_gate.cpp tests/test_consolidated.cpp tests/test_advanced_multiband.cpp tests/test_advanced_color_space.cpp tests/test_resonance_candidate.cpp tests/test_advanced_rack.cpp tests/test_smooth_tone.cpp tests/test_rack_extensions.cpp tests/test_program_opto_core.cpp tests/test_opto_hot_path.cpp tests/test_color_hot_path.cpp experiments/independent_dsp/test_original.cpp experiments/independent_dsp/test_adaptive.cpp experiments/independent_dsp/compare_dynamics.cpp experiments/independent_dsp/test_wet_duck.cpp experiments/independent_dsp/test_space_duck.cpp tests/test_sprite_frames.cpp tests/test_native_face.cpp tests/test_panel_meter.cpp tests/test_analog_catalog.cpp tests/test_recovered_modules.cpp tests/test_rack_geometry.cpp tests/test_analog_hardware_math.cpp tests/test_artwork_motion.cpp; do
  name="$(basename "$source" .cpp)"
  "${CXX:-g++}" -std=c++17 -O2 -Wall -Wextra -Wno-unused-parameter \
    -Itests/stub -ISkellCore/include -ISource -ISource/Recovered "$source" "$test_dir/ConsoleEG.o" "$test_dir/VocalPitch.o" "$test_dir/VoiceShiftCore.o" "$test_dir/SkellayDelay.o" -o "$test_dir/$name"
  "$test_dir/$name"
done


# Full recording/adlib collection with the actual vendored Flang engine.
"${CXX:-g++}" -std=c++17 -O2 -DSKELLIERE_SHARED_FLANG=1 -Itests/stub -ISkellCore/include -ISource -ISource/Recovered tests/test_milestone_presets.cpp Source/SharedFlang/NativeChorus/ChorusFx.cpp Source/SharedFlang/NativeFlangus/FlangusRT.cpp "$test_dir/ConsoleEG.o" "$test_dir/VocalPitch.o" "$test_dir/VoiceShiftCore.o" "$test_dir/SkellayDelay.o" -o "$test_dir/recording-presets"
"$test_dir/recording-presets"

"${CXX:-g++}" -std=c++17 -O2 -DSKELLIERE_SHARED_FLANG=1 -Itests/stub -ISkellCore/include -ISource -ISource/Recovered tests/test_recording_sync.cpp Source/SharedFlang/NativeChorus/ChorusFx.cpp Source/SharedFlang/NativeFlangus/FlangusRT.cpp "$test_dir/ConsoleEG.o" "$test_dir/VocalPitch.o" "$test_dir/VoiceShiftCore.o" "$test_dir/SkellayDelay.o" -o "$test_dir/recording-sync"
"$test_dir/recording-sync"

# Calibrated adlib levels, gain-only quiet response, and hot-input peak safety.
"${CXX:-g++}" -std=c++17 -O2 -DSKELLIERE_SHARED_FLANG=1 -Itests/stub -ISkellCore/include -ISource -ISource/Recovered tests/test_recording_level.cpp Source/SharedFlang/NativeChorus/ChorusFx.cpp Source/SharedFlang/NativeFlangus/FlangusRT.cpp "$test_dir/ConsoleEG.o" "$test_dir/VocalPitch.o" "$test_dir/VoiceShiftCore.o" "$test_dir/SkellayDelay.o" -o "$test_dir/recording-level"
"$test_dir/recording-level"

# Randomized chains use the actual shared Flang implementation and latency flush.
"${CXX:-g++}" -std=c++17 -O2 -DSKELLIERE_SHARED_FLANG=1 -Itests/stub -ISkellCore/include -ISource -ISource/Recovered tests/test_random_crypts.cpp Source/SharedFlang/NativeChorus/ChorusFx.cpp Source/SharedFlang/NativeFlangus/FlangusRT.cpp "$test_dir/ConsoleEG.o" "$test_dir/VocalPitch.o" "$test_dir/VoiceShiftCore.o" "$test_dir/SkellayDelay.o" -o "$test_dir/random-crypts"
"$test_dir/random-crypts"

# Check the explicit audition factory selection and actual shared Flang engine.
"${CXX:-g++}" -std=c++17 -O2 -DSKELLIERE_CORRECTED_DOPE=1 -Itests/stub -ISkellCore/include -ISource -ISource/Recovered tests/test_corrected_dope.cpp "$test_dir/ConsoleEG.o" "$test_dir/VocalPitch.o" "$test_dir/VoiceShiftCore.o" "$test_dir/SkellayDelay.o" -o "$test_dir/corrected-dope"
"$test_dir/corrected-dope"
"${CXX:-g++}" -std=c++17 -O2 -DSKELLIERE_SHARED_FLANG=1 -Itests/stub -ISkellCore/include -ISource -ISource/Recovered tests/test_flang_mono_transition.cpp "$test_dir/SkellayDelay.o" Source/SharedFlang/NativeChorus/ChorusFx.cpp Source/SharedFlang/NativeFlangus/FlangusRT.cpp -o "$test_dir/flang-mono"
"$test_dir/flang-mono"
