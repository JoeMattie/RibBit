iconsequence_app_test(mixer SOURCES
    ArmedNoteTest.cpp
    BeatGlowTest.cpp
    BumperLightsTest.cpp
    CompressorViewTest.cpp
    CutoutFaderTest.cpp
    DelayViewTest.cpp
    DinerTremoloTest.cpp
    EchoesForTheEyeTest.cpp
    EffectMixBoxTest.cpp
    EffectNamesTest.cpp
    EffectsTest.cpp
    EqInNoteTest.cpp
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
    SelectedNoteTest.cpp
    SentHistoryTest.cpp
    SpectrumOnPedalTest.cpp
    SquashHistoryTest.cpp
    TonesOnShelfTest.cpp
    TrackGroupsTest.cpp
    TremoloViewTest.cpp
    VolumeFaderTest.cpp
    SLOW DragEffectsTest.cpp EffectBarTest.cpp EffectPresetsTest.cpp EffectShelfTest.cpp MasterPlacesTest.cpp
         PedalTest.cpp SavingPresetsTest.cpp StereoPumperTest.cpp
    ALONE MixerPanelTest.cpp)

# More than the others have: a slow machine at GitHub needed 109 seconds.
set_tests_properties(app_mixer_tests PROPERTIES TIMEOUT 300)
