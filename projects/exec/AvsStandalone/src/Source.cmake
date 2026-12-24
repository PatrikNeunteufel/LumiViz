# ==============================================================================
# Source.cmake for executable src/
# CMake Architecture V2 - Source Collection
# ==============================================================================
# Location: projects/exec/AvsStandalone/src/Source.cmake
# Target:   AvsStandalone — isolated test of the AVS render path (Session 43)
# ==============================================================================

dbg(${DBG_OFTEN}
    "${CMAKE_CURRENT_LIST_DIR}/Source.cmake
          =============================================\n" ID INCLUDE_MSG)

# ==============================================================================
# Local file lists for THIS directory
# ==============================================================================

# The app's closure of the multi-effect host is compiled in DIRECTLY (as in
# MilkdropStandalone): the executables phase runs BEFORE the app container,
# LumiViz.Core does not exist here yet. Explicit list — if the host grows,
# this must grow with it (the linker reports it).
set(_myviz_src "${CMAKE_SOURCE_DIR}/projects/apps/LumiViz/src")

set(_local_sources
    "${CMAKE_CURRENT_LIST_DIR}/main.cpp"
    "${_myviz_src}/visualizers/MultiEffectVisualizer.cpp"
    "${_myviz_src}/visualizers/AvsChainTranslator.cpp"
    "${_myviz_src}/visualizers/ChainSerializer.cpp"
    "${_myviz_src}/visualizers/MilkdropVisualizer.cpp"
    "${_myviz_src}/visualizers/MilkdropSerializer.cpp"
    "${_myviz_src}/visualizers/VisualizerBase.cpp"
    "${_myviz_src}/visualizers/FeedbackBuffer.cpp"
    "${_myviz_src}/visualizers/ScopeRenderer.cpp"
    "${_myviz_src}/visualizers/ScriptVariables.cpp"
    "${_myviz_src}/visualizers/FieldBindings.cpp"
    "${_myviz_src}/visualizers/modules/ColorGradientModule.cpp"
    "${_myviz_src}/visualizers/modules/SuperscopeModule.cpp"
    "${_myviz_src}/visualizers/modules/ScriptGridModule.cpp"
    "${_myviz_src}/visualizers/modules/ScriptLutModule.cpp"
    "${_myviz_src}/scripting/ScriptSlotHost.cpp"
    "${_myviz_src}/scripting/LuaScriptEngine.cpp"
    "${_myviz_src}/services/VideoFrameCache.cpp"
    "${_myviz_src}/services/LiveVideoFeed.cpp"
    # Shape node (S121): the shape and its place in the bundled data
    "${_myviz_src}/shape/Kontur.cpp"
    "${_myviz_src}/shape/Zeichenform.cpp"
    "${_myviz_src}/shape/Tonform.cpp"  # Contour.cpp discards remembered entries there
    "${_myviz_src}/core/Mitgeliefert.cpp"
    # Shared with MilkdropStandalone (S74): real music as audio source
    "${CMAKE_SOURCE_DIR}/projects/exec/common/AudioFileSource.cpp"
)

set(_local_headers
)

set(_local_includes
    "${CMAKE_SOURCE_DIR}/projects/apps/LumiViz/include"
    "${CMAKE_SOURCE_DIR}/projects/exec/common"
)

set(_local_templates
)

set(_local_inlines
)

set(_local_impl
)

# MSVC: MultiEffectVisualizer.cpp exceeds the COFF section limit (fatal
# error C1128 in the debug build, S66) — /bigobj for this file only (pattern
# UI/panels/Source.cmake; the property is directory-scoped and therefore has
# to be set in EVERY target directory that compiles the file).
set_source_files_properties("${_myviz_src}/visualizers/MultiEffectVisualizer.cpp"
    PROPERTIES COMPILE_OPTIONS "$<$<CXX_COMPILER_ID:MSVC>:/bigobj>")

# ==============================================================================
# Aggregate to TARGET variables
# ==============================================================================

list(APPEND ${TARGET_NAME}_SOURCES   ${_local_sources})
list(APPEND ${TARGET_NAME}_HEADERS   ${_local_headers})
list(APPEND ${TARGET_NAME}_TEMPLATES ${_local_templates})
list(APPEND ${TARGET_NAME}_INLINES   ${_local_inlines})
list(APPEND ${TARGET_NAME}_IMPL      ${_local_impl})
list(APPEND ${TARGET_NAME}_INCLUDES  ${_local_includes})

# ==============================================================================
# Cleanup local variables
# ==============================================================================

unset(_local_sources)
unset(_local_headers)
unset(_local_templates)
unset(_local_inlines)
unset(_local_impl)
unset(_local_includes)
unset(_myviz_src)
