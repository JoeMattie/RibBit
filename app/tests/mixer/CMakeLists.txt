iconsequence_app_test(mixer SOURCES
    BeatGlowTest.cpp
    BumperLightsTest.cpp
    CompressorViewTest.cpp
    CutoutFaderTest.cpp
    DinerTremoloTest.cpp
    EchoesForTheEyeTest.cpp
    EffectMixBoxTest.cpp
    EffectNamesTest.cpp
    EqOnPedalTest.cpp
    EqPointsOnPedalTest.cpp
    EqViewTest.cpp
    FaintZeroTest.cpp
    FallingBarsTest.cpp
    FilterViewTest.cpp
    FlickSwitchTest.cpp
    FrogMouthTest.cpp
    GaugeNeedlesTest.cpp
    GlassPlacesTest.cpp
    GoalButtonTest.cpp
    GroupPlacesTest.cpp
    HeardCutoffsTest.cpp
    HeardRoundTest.cpp
    HeardSquashTest.cpp
    HeardTonesTest.cpp
    HitsForTheEyeTest.cpp
    LargeViewStaysTest.cpp
    LevelBlocksTest.cpp
    LevelMetersTest.cpp
    ListScreenTest.cpp
    ListeningVolumeTest.cpp
    MixerButtonTest.cpp
    MovedByHandTest.cpp
    MovingFadersTest.cpp
    MuteSoloTest.cpp
    PictureTest.cpp
    PointScreenTest.cpp
    PumpViewTest.cpp
    PumperViewTest.cpp
    RackColumnsTest.cpp
    ReverbNeedlesTest.cpp
    ReverbViewTest.cpp
    SentHistoryTest.cpp
    SpectrumOnPedalTest.cpp
    SquashHistoryTest.cpp
    TonesOnShelfTest.cpp
    TrackGroupsTest.cpp
    TremoloViewTest.cpp
    VolumeFaderTest.cpp
    SLOW ArmedNoteTest.cpp DelayViewTest.cpp DragEffectsTest.cpp EffectBarTest.cpp EffectPresetsTest.cpp
         EffectShelfTest.cpp EffectsTest.cpp EqInNoteTest.cpp MasterPlacesTest.cpp PedalTest.cpp
         SavingPresetsTest.cpp SelectedNoteTest.cpp StereoPumperTest.cpp
    ALONE MixerPanelTest.cpp)

set_tests_properties(app_mixer_tests PROPERTIES TIMEOUT 300)
if(WIN32)
    # PedalTest already runs on its own. It took 112 seconds on Windows before Test 77.
    set_tests_properties(app_mixer_tests_PedalTest PROPERTIES TIMEOUT 180)
endif()
