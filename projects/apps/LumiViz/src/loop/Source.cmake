# ==============================================================================
# Source.cmake for src/loop/
# CMake Architecture V2 - App-Container Template
# ==============================================================================
# Loop (docs/audio/Loop_Konzept.md): model, file `.lvloop`, compute core,
# sound generator (the source in the mixer), kit, loop player (the loop alone), panel.
# ==============================================================================

dbg(DBG_OFTEN
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

# Set local lists for this directory
set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/Chord.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ChordDialog.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ChordWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Recording.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/RecordingWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Exchange.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ShapeWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Selection.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Editing.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BendCurve.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ClipEffectWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/DrumEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/DrumKit.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Effects.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ChordDiagramImage.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Noises.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Fundamental.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Instrument.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Deluxe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CoreView.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CoreCurveEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/CoreFile.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Keyboard.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/InstrumentCreator.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/InstrumentPalette.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/InstrumentEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BodyBuildPlan.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Body.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/TimeStretcher.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PYin.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Psola.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Autotune.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Bounce.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BounceJob.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PitchCache.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Soundboard.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BridgeTone.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ToneState.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/InstrumentEditorLanes.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/InstrumentEditorVoices.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/InstrumentEditorBow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Voices.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/VoiceRow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Kit.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/KitWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/SoundSelection.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/SoundGenerator.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Loop.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/LoopPanel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/MidiFile.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/MidiExport.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/MidiWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/MidiLoop.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/MidiWriter.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/SympatheticResonance.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ComposerQueries.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/OpenLoops.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Level.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ComputeCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/StringSets.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/StringPlan.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/StringImage.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/StringRow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Sample.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/SamplePrompt.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/SichttestActions.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/SignalPath.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Articulation.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/StrumRow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/GridRow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/LoopPlayer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ClipCurve.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BarRuler.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BarRulerTempo.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ToneJob.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ToneCache.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Waveform.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ExportJob.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/ExportWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Freeze.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/FreezeJob.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/TimeLane.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/Tempo.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/TempoRow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/WavePattern.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/WaveSound.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/WaveEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/RecordingClock.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/LatencyWindow.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/PedalPlan.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/BowPlan.cpp"
)
set(_local_headers
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Chord.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ChordDialog.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ChordWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Recording.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/RecordingWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Exchange.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ShapeWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Info.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Selection.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/EffectBlocks.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Editing.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/BendCurve.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ClipEffectWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/OpenLoops.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Level.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/DrumEditor.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/DrumKit.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Effects.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ChordDiagramImage.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Noises.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Fundamental.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Deluxe.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/CoreView.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/CoreCurveEditor.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/CoreFile.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Keyboard.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ClipCurve.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/BarRuler.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Instrument.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/InstrumentCreator.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/InstrumentPalette.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/InstrumentEditor.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/BodyBuildPlan.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Body.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Kit.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/KitWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/SoundSelection.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/SoundGenerator.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Loop.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/LoopPanel.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/MidiFile.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/MidiExport.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/MidiWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/MidiLoop.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/MidiWriter.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/SympatheticResonance.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ComputeCore.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/StringSets.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/StringPlan.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/StringImage.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/StringRow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Sample.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/SamplePrompt.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/SichttestActions.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/SignalPath.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Articulation.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Voices.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/VoiceRow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/StrumRow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/GridRow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/LoopPlayer.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ToneJob.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ToneCache.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Waveform.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ExportJob.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ExportWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Freeze.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/TimeStretcher.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/PYin.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Psola.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Autotune.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Bounce.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/BounceJob.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/PitchCache.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Soundboard.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/BridgeTone.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Once.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/ToneState.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/FreezeJob.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/TimeLane.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Tempo.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/TempoRow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/WavePattern.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/WaveSound.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/WaveEditor.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/RecordingClock.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/LatencyWindow.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/PedalPlan.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/BowPlan.hpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../include/loop/Piecewise.hpp"
)
set(_local_templates
    # (no templates - *.t; *.tpp)
)
set(_local_inlines
    # (no inlines - *.inl)
)
set(_local_impl
    # (no impl - *.impl)
)
set(_local_modules
    # (no modules - *.cxx)
)
set(_local_includes
    # (no impl - *.?)
)

dbg(DBG_NORMAL "Found sources  : ${_local_sources}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found headers  : ${_local_headers}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found templates: ${_local_templates}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found inlines  : ${_local_inlines}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found impl     : ${_local_impl}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found modules  : ${_local_modules}" ID DEB_FOUND_MSG)
dbg(DBG_NORMAL "Found includes : ${_local_includes}" ID DEB_FOUND_MSG)

# Aggregate to parent scope
list(APPEND ${TARGET_NAME}_SOURCES ${_local_sources})
list(APPEND ${TARGET_NAME}_HEADERS ${_local_headers})
list(APPEND ${TARGET_NAME}_TEMPLATES ${_local_templates})
list(APPEND ${TARGET_NAME}_INLINES ${_local_inlines})
list(APPEND ${TARGET_NAME}_IMPL ${_local_impl})
list(APPEND ${TARGET_NAME}_MODULES ${_local_modules})
list(APPEND ${TARGET_NAME}_INCLUDES ${_local_includes})

# Optional cleanup (cosmetic)
unset(_local_sources)
unset(_local_headers)
unset(_local_templates)
unset(_local_inlines)
unset(_local_impl)
unset(_local_modules)
unset(_local_includes)
