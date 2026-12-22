# ==============================================================================
# Source.cmake for tests/unit/
# CMake Architecture V2 - App-Container Template
# ==============================================================================
#
# Unit Tests:
#   - Fast, isolated tests
#   - No external dependencies
#   - Run on every build
#
# ==============================================================================


# Set local lists for this directory
set(_local_sources
    # (sources - *.c; *.cpp)
    "${CMAKE_CURRENT_LIST_DIR}/test_main.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ServiceContainer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_EventBus.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_CommandBus.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PipelineSchema.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_EqualizerMigration.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PulsingMigration.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_WaveformMigration.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_OscilloscopeMigration.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_SuperscopeMigration.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ColorGradientModule.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LuaScriptEngine.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_EelTranspiler.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_AlbumCover.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_AvsParser.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkdropSamplerName.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkParser.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkScriptContract.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkdropPreset.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkShaderClassifier.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkdropSerializer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_HlslTranspiler.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkdropGlSmoke.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_BloomGlSmoke.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Scope3DGlSmoke.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Screenshot.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Shortcuts.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_TexerIIGlSmoke.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ListEnabledGlSmoke.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_DmoveFixpunkt.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MovementScheiben.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_AvsChainTranslator.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ChainSerializer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_NodePresetStore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShaderVorlagen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_FieldDocs.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_HandbuchBeispiele.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_FieldBindings.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_TextTags.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LyricsModel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_SongtextQuelle.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_FeldSteuerungGl.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_FieldInventory.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ParamScript.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ScriptVariablesGl.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_EffectPalette.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_HostSwitcher.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerBelege.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerMischer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerWiedergabe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerNahtR3.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerBildquelle.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerMessung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerSitzung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerPanel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_AchseBilder.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerBearbeiten.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerPegelform.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerFormPresets.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerMute.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerVorlagen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerSichttestStart.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerTonfuehrung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerAbgleich.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerClipLautheit.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerLautheit.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerBegrenzer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerNahtTon.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerBelegeTon.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ComposerNahtMixer.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBelegeTon.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopInstrument.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSample.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopGrundton.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBelegeAufnahme.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeBelege.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeKontur.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeKnoten.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeTon.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeZeichnen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeFenster.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeSvg.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeBild.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShapeSpruenge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_XyScopeKnoten.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAkkord.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAkkordFenster.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAkkordDialog.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAkkordVoicing.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopGriffbild.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorTab.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorVerbunden.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAufnahme.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAufnahmeFenster.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDrumQuellen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAuswahl.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBausteine.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSaiten.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSaiteKs.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSaiteWg.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKorpus.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopCreatorTuning.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopCreatorSaite.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorSaiten.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSpielweise.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSpielweiseKlang.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopCreatorSpielweise.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorSpielweise.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorZoom.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWerte.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTonThreads.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTonspeicher.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTonauftrag.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWellenform.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopExport.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopFreeze.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopFreezeSpielen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopFreezeBedienung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopStart.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEinmal.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopVorab.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_WavDatei.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopClipEffekte.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEffekte.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsHammerPedal.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsMitschwingen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopMitschwingen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopGeraeusche.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDeluxe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopInstrumentEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKernEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopInstrumentPalette.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopFader.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopZeitspur.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTempo.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTempoZeile.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopNotenStimme.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopPedal.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopExpression.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopVibratoPitch.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSaiteSpuren.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopHammerSaite.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopHammerTon.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopLeiserAnschlag.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKleinEigen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopFft.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentCore.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModels.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsStab.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsMembran.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsKlasse1.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsZunge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBlech.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBlechBausteine.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsBlechBindung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureAnblasschwelle.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsZupf.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureUmlauf.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentModelsZupfBezug.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopZupfKern.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopZupfInstrumente.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopStab.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTrommel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKlasse1.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopZunge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBlech.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopModelled.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Hoerlisten.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDehner.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDehnerPruefstein.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAutotune.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopFolgtTempo.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopBounce.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSteuersignal.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopPYin.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Teiltonmessung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Kurvenabstand.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasure.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentMeasureSetzen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentQuellen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_InstrumentStimmen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamander.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderStruktur.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderSetzen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderProbe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderZiel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderSuche.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSalamanderHoerproben.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperAuswertung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperBauplan.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperDatei.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperKlang.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperEigen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperLoch.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperLuftraum.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperRohr.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperMobilitaet.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperNetz.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperPlatte.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperPruefstein.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKoerperStatistik.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSaiteExpression.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorSpuren.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorStimmen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopClipExpression.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSpurenBeispiel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKits.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopPegel.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKitFenster.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopTakteSprung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEffekteSchalter.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopKern.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAustausch.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAustauschMenue.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSwingOffset.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWaveMuster.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWaveKlang.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWaveEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWaveTaktachse.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopAufnahmeUhr.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PublishAustausch.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopWiedergabe.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopSpieler.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopComposerAbfragen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopArrangement.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopDrumEditor.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PaletteUi.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkdropGestaltung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_NseelZufall.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkdropFft.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MilkdropAudio.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_EigeneUniforms.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ScriptContext.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ScriptFormatter.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_MeshWarpWrapper.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_GpuParticlesWrapper.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PixelFilterWrapper.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ScriptModules.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_BeatEstimator.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_GpuPreference.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Mitgeliefert.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Suchordner.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ZipArchiv.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Datensicherung.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_DatensicherungDialoge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PublishSammler.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PublishPacken.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PublishImport.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PublishFreeze.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_PublishDialoge.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopEditorLage.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopNachImport.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopMenues.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopMidiDatei.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopMidiExport.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopMidiFenster.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopMidiLoop.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_LoopMitlaufen.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_EffectChain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShadertoyWrapper.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_ShaderVertrag.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_IsfImport.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_IsfFilterWrapper.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_IsfGlSmoke.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_Playlist.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test_VisualizerPresetManager.cpp"
)
set(_local_headers
    # (headers - *.h; *.hpp)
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

dbg(DBG_NORMAL "Aggregated sources  : ${${TARGET_NAME}_SOURCES}" ID DEB_AGG)
dbg(DBG_NORMAL "Aggregated headers  : ${${TARGET_NAME}_HEADERS}" ID DEB_AGG)
dbg(DBG_NORMAL "Aggregated templates: ${${TARGET_NAME}_TEMPLATES}" ID DEB_AGG)
dbg(DBG_NORMAL "Aggregated inlines  : ${${TARGET_NAME}_INLINES}" ID DEB_AGG)
dbg(DBG_NORMAL "Aggregated impl     : ${${TARGET_NAME}_IMPL}" ID DEB_AGG)
dbg(DBG_NORMAL "Aggregated modules  : ${${TARGET_NAME}_MODULES}" ID DEB_AGG)
dbg(DBG_NORMAL "Aggregated includes : ${${TARGET_NAME}_INCLUDES}" ID DEB_AGG)

# Optional cleanup (cosmetic)
unset(_local_sources)
unset(_local_headers)
unset(_local_templates)
unset(_local_inlines)
unset(_local_impl)
unset(_local_modules)
unset(_local_includes)

dbg(DBG_ULTRA_RARE "include subfolders:" ID INCLUDE_MSG)
# Include subfolders recursively (activate as needed)
# include("${CMAKE_CURRENT_LIST_DIR}/subfolder/Source.cmake")

