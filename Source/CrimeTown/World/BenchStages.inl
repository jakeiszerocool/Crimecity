// Made by Art/Source/bench.py. Do not edit by hand.
#if defined(BENCH_KINDS)
enum class EBenchDrive : uint8 { Dial, Give, Click, Level, Swing, Target, Off, Act, Good, Round, Wave, Pour, Count };
enum class EBenchMove : uint8 { TurnX, TurnY, TurnZ, MoveX, MoveY, MoveZ, GrowX, GrowY, GrowZ, GrowAll, Show };
#elif defined(BENCH_MOTIONS)
{EBenchDrive::Give, EBenchMove::TurnY, 0.0f, 90.0f},
{EBenchDrive::Give, EBenchMove::TurnY, 0.0f, 90.0f},
{EBenchDrive::Dial, EBenchMove::TurnY, -72.0f, 72.0f},
{EBenchDrive::Act, EBenchMove::TurnX, 0.0f, -5.0f},
{EBenchDrive::Give, EBenchMove::TurnY, -120.0f, 120.0f},
{EBenchDrive::Dial, EBenchMove::TurnY, -135.0f, 135.0f},
{EBenchDrive::Wave, EBenchMove::TurnY, 0.0f, 7.0f},
{EBenchDrive::Give, EBenchMove::TurnY, -120.0f, 120.0f},
{EBenchDrive::Dial, EBenchMove::TurnY, -135.0f, 135.0f},
{EBenchDrive::Give, EBenchMove::TurnY, 0.0f, 5.0f},
{EBenchDrive::Give, EBenchMove::MoveX, 0.0f, 2.6f},
{EBenchDrive::Dial, EBenchMove::TurnY, -135.0f, 135.0f},
{EBenchDrive::Give, EBenchMove::TurnY, 0.0f, 11.0f},
{EBenchDrive::Give, EBenchMove::MoveX, 0.0f, -4.0f},
{EBenchDrive::Give, EBenchMove::MoveZ, 0.0f, 2.8f},
{EBenchDrive::Dial, EBenchMove::TurnY, 30.0f, 150.0f},
{EBenchDrive::Dial, EBenchMove::TurnY, 0.0f, -330.0f},
{EBenchDrive::Good, EBenchMove::TurnY, 0.0f, 40.0f},
{EBenchDrive::Round, EBenchMove::TurnY, 0.0f, 35.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.04375f, 2.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.1688f, 2.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.2938f, 2.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.4188f, 2.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.5437f, 2.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.6687f, 2.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.7937f, 2.0f},
{EBenchDrive::Click, EBenchMove::Show, 0.9187f, 2.0f},
{EBenchDrive::Dial, EBenchMove::TurnY, -38.0f, 38.0f},
{EBenchDrive::Act, EBenchMove::MoveZ, 0.0f, -0.7f},
{EBenchDrive::Level, EBenchMove::GrowZ, 0.3f, 11.5f},
{EBenchDrive::Level, EBenchMove::GrowZ, 0.05f, 14.0f},
{EBenchDrive::Pour, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Pour, EBenchMove::GrowZ, 1.0f, 25.0f},
{EBenchDrive::Pour, EBenchMove::TurnY, 0.0f, -34.0f},
{EBenchDrive::Level, EBenchMove::GrowZ, 0.1f, 27.0f},
{EBenchDrive::Pour, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Pour, EBenchMove::GrowZ, 1.0f, 32.0f},
{EBenchDrive::Level, EBenchMove::GrowZ, 1.0f, 18.5f},
{EBenchDrive::Pour, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Pour, EBenchMove::GrowZ, 1.0f, 21.0f},
{EBenchDrive::Wave, EBenchMove::MoveZ, -1.0f, 1.0f},
{EBenchDrive::Level, EBenchMove::MoveZ, 0.0f, 30.0f},
{EBenchDrive::Wave, EBenchMove::TurnX, 2.0f, -2.0f},
{EBenchDrive::Level, EBenchMove::MoveZ, 0.0f, 19.6f},
{EBenchDrive::Pour, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Pour, EBenchMove::GrowZ, 1.0f, 16.0f},
{EBenchDrive::Wave, EBenchMove::TurnY, -5.0f, 6.0f},
{EBenchDrive::Level, EBenchMove::MoveZ, 0.0f, 10.6f},
{EBenchDrive::Pour, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Pour, EBenchMove::GrowZ, 1.0f, 22.0f},
{EBenchDrive::Level, EBenchMove::Show, 0.3f, 2.0f},
{EBenchDrive::Wave, EBenchMove::MoveZ, 0.0f, 1.2f},
{EBenchDrive::Wave, EBenchMove::TurnZ, 0.0f, -25.0f},
{EBenchDrive::Level, EBenchMove::TurnY, -120.0f, 120.0f},
{EBenchDrive::Level, EBenchMove::TurnX, 0.0f, -300.0f},
{EBenchDrive::Level, EBenchMove::TurnX, -60.0f, 30.0f},
{EBenchDrive::Pour, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Wave, EBenchMove::MoveZ, 0.0f, -6.0f},
{EBenchDrive::Level, EBenchMove::TurnY, -120.0f, 120.0f},
{EBenchDrive::Target, EBenchMove::MoveZ, 0.0f, 32.0f},
{EBenchDrive::Round, EBenchMove::GrowAll, 0.55f, 1.15f},
{EBenchDrive::Swing, EBenchMove::MoveZ, 0.0f, 32.0f},
{EBenchDrive::Act, EBenchMove::MoveX, 0.0f, -17.0f},
{EBenchDrive::Act, EBenchMove::TurnY, -24.0f, 0.0f},
{EBenchDrive::Off, EBenchMove::TurnZ, 7.0f, -7.0f},
{EBenchDrive::Act, EBenchMove::TurnY, -38.0f, 0.0f},
{EBenchDrive::Act, EBenchMove::MoveZ, 9.0f, 0.0f},
{EBenchDrive::Off, EBenchMove::TurnY, -22.0f, 22.0f},
{EBenchDrive::Swing, EBenchMove::MoveZ, 0.0f, 1.6f},
{EBenchDrive::Round, EBenchMove::Show, 0.1f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.3f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.7f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.9f, 2.0f},
{EBenchDrive::Round, EBenchMove::MoveX, 0.0f, 8.0f},
{EBenchDrive::Act, EBenchMove::MoveZ, 0.0f, -2.2f},
{EBenchDrive::Act, EBenchMove::TurnY, 0.0f, 45.0f},
{EBenchDrive::Target, EBenchMove::MoveX, 0.0f, 48.0f},
{EBenchDrive::Swing, EBenchMove::MoveX, 0.0f, 48.0f},
{EBenchDrive::Act, EBenchMove::MoveZ, 0.0f, -3.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.1f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.3f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.5f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.7f, 2.0f},
{EBenchDrive::Round, EBenchMove::Show, 0.9f, 2.0f},
{EBenchDrive::Swing, EBenchMove::MoveZ, 0.0f, 40.0f},
{EBenchDrive::Wave, EBenchMove::TurnY, -1.5f, 1.5f},
{EBenchDrive::Swing, EBenchMove::GrowZ, 0.82f, 1.0f},
{EBenchDrive::Swing, EBenchMove::MoveZ, 0.0f, 2.6f},
{EBenchDrive::Target, EBenchMove::MoveX, 0.0f, 76.0f},
{EBenchDrive::Wave, EBenchMove::GrowZ, 0.9f, 1.12f},
{EBenchDrive::Round, EBenchMove::GrowAll, 1.0f, 0.55f},
{EBenchDrive::Swing, EBenchMove::TurnZ, -26.0f, 26.0f},
{EBenchDrive::Act, EBenchMove::Show, 0.05f, 2.0f},
#elif defined(BENCH_PIECES)
{TEXT("SM_BenchDoor"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 0, 0}, // PickLock
{TEXT("SM_BenchLockRing"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 0, 0}, // PickLock
{TEXT("SM_BenchLockPlug"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 0, 1}, // PickLock
{TEXT("SM_BenchWrench"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 1, 1}, // PickLock
{TEXT("SM_BenchPick"), FVector(0.00, 1.00, 0.00), FQuat(-0.12068, -0.01696, 0.13814, 0.98289), 1.0f, -1, 2, 2}, // PickLock
{TEXT("SM_BenchFurnacePanel"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 4, 0}, // SetFurnace
{TEXT("SM_BenchGauge"), FVector(11.00, 0.00, 5.20), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 4, 0}, // SetFurnace
{TEXT("SM_BenchNeedle"), FVector(11.00, 1.90, 5.20), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 4, 1}, // SetFurnace
{TEXT("SM_BenchKnob"), FVector(11.00, 0.00, -8.80), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 5, 1}, // SetFurnace
{TEXT("SM_BenchSawBench"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 6, 0}, // SetSaw
{TEXT("SM_BenchSawBlade"), FVector(-9.00, -6.00, -13.00), FQuat(0.00000, 0.00000, -0.70711, 0.70711), 1.0f, -1, 6, 1}, // SetSaw
{TEXT("SM_BenchGauge"), FVector(12.50, 0.00, 1.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 0.9f, -1, 7, 0}, // SetSaw
{TEXT("SM_BenchNeedle"), FVector(12.50, 1.70, 1.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 0.9f, -1, 7, 1}, // SetSaw
{TEXT("SM_BenchKnob"), FVector(0.00, 14.40, -20.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 8, 1}, // SetSaw
{TEXT("SM_BenchKitchenWall"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 9, 0}, // HangCabinets
{TEXT("SM_BenchCabinet"), FVector(0.00, 0.00, -6.00), FQuat(0.00000, -0.04362, 0.00000, 0.99905), 1.0f, -1, 9, 1}, // HangCabinets
{TEXT("SM_BenchLevel"), FVector(0.00, 0.40, 24.70), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 1, 10, 0}, // HangCabinets
{TEXT("SM_BenchLevelVial"), FVector(0.00, 1.15, 0.30), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 2, 10, 0}, // HangCabinets
{TEXT("SM_BenchLevelBubble"), FVector(-2.60, 1.45, 0.62), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 2, 10, 1}, // HangCabinets
{TEXT("SM_BenchKnob"), FVector(25.60, 1.50, 25.50), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 0.62f, -1, 11, 1}, // HangCabinets
{TEXT("SM_BenchLightBox"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 12, 0}, // SetBone
{TEXT("SM_BenchBoneNear"), FVector(-2.20, 1.20, 1.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 12, 0}, // SetBone
{TEXT("SM_BenchBoneFar"), FVector(3.40, 1.20, -1.80), FQuat(0.00000, -0.09585, 0.00000, 0.99540), 1.0f, -1, 12, 3}, // SetBone
{TEXT("SM_BenchPullStrap"), FVector(14.00, 1.50, -15.50), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 15, 1}, // SetBone
{TEXT("SM_BenchSafeDoor"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 16, 0}, // CrackSafe
{TEXT("SM_BenchSafeDial"), FVector(-6.00, 1.40, 2.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 16, 1}, // CrackSafe
{TEXT("SM_BenchSafeHandle"), FVector(15.50, 1.00, -8.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 17, 2}, // CrackSafe
{TEXT("SM_BenchListener"), FVector(16.50, 1.00, 11.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 19, 0}, // CrackSafe
{TEXT("SM_BenchLedGreen"), FVector(0.00, 3.16, -4.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 19, 1}, // CrackSafe
{TEXT("SM_BenchLedGreen"), FVector(0.00, 3.16, -3.15), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 20, 1}, // CrackSafe
{TEXT("SM_BenchLedGreen"), FVector(0.00, 3.16, -1.90), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 21, 1}, // CrackSafe
{TEXT("SM_BenchLedGreen"), FVector(0.00, 3.16, -0.65), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 22, 1}, // CrackSafe
{TEXT("SM_BenchLedAmber"), FVector(0.00, 3.16, 0.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 23, 1}, // CrackSafe
{TEXT("SM_BenchLedAmber"), FVector(0.00, 3.16, 1.85), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 24, 1}, // CrackSafe
{TEXT("SM_BenchLedRed"), FVector(0.00, 3.16, 3.10), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 25, 1}, // CrackSafe
{TEXT("SM_BenchLedRed"), FVector(0.00, 3.16, 4.35), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 3, 26, 1}, // CrackSafe
{TEXT("SM_BenchSkinWound"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 27, 0}, // DigOut
{TEXT("SM_BenchWound"), FVector(0.00, 0.00, 1.55), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 27, 0}, // DigOut
{TEXT("SM_BenchTray"), FVector(13.50, -7.00, -0.60), FQuat(0.00000, 0.00000, 0.15643, 0.98769), 1.0f, -1, 27, 0}, // DigOut
{TEXT("SM_BenchTweezers"), FVector(0.00, 0.00, 2.20), FQuat(0.15643, 0.00000, 0.00000, 0.98769), 1.0f, -1, 27, 2}, // DigOut
{TEXT("SM_BenchAlarmBox"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // CutAlarm
{TEXT("SM_BenchSteelBox"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // CutPower
{TEXT("SM_BenchMachine"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // FixPins
{TEXT("SM_BenchFencePosts"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // MendFence
{TEXT("SM_BenchRadioChassis"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // FixJunk
{TEXT("SM_BenchStudBay"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // WireRoom
{TEXT("SM_BenchTableTop"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // BagUp
{TEXT("SM_BenchScale"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 0}, // BagUp
{TEXT("SM_BenchBagFill"), FVector(0.00, -2.40, 3.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 29, 1}, // BagUp
{TEXT("SM_BenchBagFront"), FVector(0.00, -2.40, 1.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 30, 0}, // BagUp
{TEXT("SM_BenchJar"), FVector(-19.00, -9.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 30, 0}, // BagUp
{TEXT("SM_BenchBags"), FVector(18.00, -4.00, 0.00), FQuat(0.00000, 0.00000, -0.15643, 0.98769), 1.0f, -1, 30, 0}, // BagUp
{TEXT("SM_BenchFoundry"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 30, 0}, // PourMetal
{TEXT("SM_BenchMold"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 30, 0}, // PourMetal
{TEXT("SM_BenchMoltenFill"), FVector(0.00, 0.60, 3.20), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 30, 1}, // PourMetal
{TEXT("SM_BenchMoltenStream"), FVector(0.00, 0.00, 3.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 31, 2}, // PourMetal
{TEXT("SM_BenchLadle"), FVector(10.50, 0.00, 24.00), FQuat(0.00000, -0.06976, 0.00000, 0.99756), 1.0f, -1, 33, 1}, // PourMetal
{TEXT("SM_BenchParlor"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 34, 0}, // MilkCows
{TEXT("SM_BenchMilkFill"), FVector(0.00, 0.00, 1.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 34, 1}, // MilkCows
{TEXT("SM_BenchMilkStream"), FVector(0.00, 0.00, 1.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 35, 2}, // MilkCows
{TEXT("SM_BenchMilkJar"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 37, 0}, // MilkCows
{TEXT("SM_BenchTruckBox"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 37, 0}, // FillTruck
{TEXT("SM_BenchSpuds"), FVector(0.00, 0.00, -2.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 37, 1}, // FillTruck
{TEXT("SM_BenchSpudFall"), FVector(3.50, 0.00, 3.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 38, 3}, // FillTruck
{TEXT("SM_BenchBelt"), FVector(0.00, 0.00, 24.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 41, 0}, // FillTruck
{TEXT("SM_BenchLogTruck"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 41, 0}, // LoadLogs
{TEXT("SM_BenchGrapple"), FVector(0.00, 0.40, 22.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 41, 2}, // LoadLogs
{TEXT("SM_BenchSandPile"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 43, 0}, // FillSandbags
{TEXT("SM_BenchSandbag"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 43, 0}, // FillSandbags
{TEXT("SM_BenchSandFill"), FVector(0.00, 0.00, 2.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 43, 1}, // FillSandbags
{TEXT("SM_BenchSandStream"), FVector(0.00, 0.00, 14.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 44, 2}, // FillSandbags
{TEXT("SM_BenchShovel"), FVector(5.50, 0.00, 31.00), FQuat(0.00000, 0.52992, 0.00000, 0.84805), 1.0f, -1, 46, 1}, // FillSandbags
{TEXT("SM_BenchSlabForm"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 47, 0}, // PourSlab
{TEXT("SM_BenchSlabFill"), FVector(0.00, 0.00, -3.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 47, 1}, // PourSlab
{TEXT("SM_BenchSlabStream"), FVector(6.00, -2.00, -2.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 48, 2}, // PourSlab
{TEXT("SM_BenchChute"), FVector(4.00, -2.00, 18.00), FQuat(0.00000, -0.17365, 0.00000, 0.98481), 1.0f, -1, 50, 0}, // PourSlab
{TEXT("SM_BenchStove"), FVector(20.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 50, 0}, // Cook
{TEXT("SM_BenchPan"), FVector(0.00, -4.00, 2.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 50, 0}, // Cook
{TEXT("SM_BenchSteak"), FVector(0.00, -4.00, 3.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 50, 0}, // Cook
{TEXT("SM_BenchSteakTrim"), FVector(0.00, -4.00, 3.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 50, 1}, // Cook
{TEXT("SM_BenchSizzleDrop"), FVector(0.00, -4.00, 3.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 51, 2}, // Cook
{TEXT("SM_BenchProbe"), FVector(2.50, -4.00, 3.60), FQuat(0.00000, 0.27564, 0.00000, 0.96126), 1.0f, -1, 53, 0}, // Cook
{TEXT("SM_BenchGauge"), FVector(10.00, -4.00, 15.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 0.72f, -1, 53, 0}, // Cook
{TEXT("SM_BenchNeedle"), FVector(10.00, -2.60, 15.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 0.72f, -1, 53, 1}, // Cook
{TEXT("SM_BenchPipeWall"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 54, 0}, // FixPipes
{TEXT("SM_BenchPipeNut"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 54, 1}, // FixPipes
{TEXT("SM_BenchPipeWrench"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 55, 1}, // FixPipes
{TEXT("SM_BenchDrip"), FVector(1.00, 1.00, -5.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 56, 2}, // FixPipes
{TEXT("SM_BenchGauge"), FVector(-13.00, 3.20, 12.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 58, 0}, // FixPipes
{TEXT("SM_BenchNeedle"), FVector(-13.00, 5.10, 12.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 58, 1}, // FixPipes
{TEXT("SM_BenchTrunk"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 59, 0}, // FellTree
{TEXT("SM_BenchNotch"), FVector(0.00, 0.00, -16.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 59, 2}, // FellTree
{TEXT("SM_BenchAxe"), FVector(36.00, 15.00, -16.00), FQuat(0.00000, 0.00000, -1.00000, -0.00000), 1.0f, -1, 61, 3}, // FellTree
{TEXT("SM_BenchFloorBoards"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 64, 0}, // LayFloor
{TEXT("SM_BenchLooseBoard"), FVector(0.00, 8.50, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 64, 1}, // LayFloor
{TEXT("SM_BenchNail"), FVector(0.00, 3.40, 2.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 65, 0}, // LayFloor
{TEXT("SM_BenchHammer"), FVector(0.00, 3.40, 4.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 65, 2}, // LayFloor
{TEXT("SM_BenchFrameSite"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 67, 0}, // RaiseFrame
{TEXT("SM_BenchWallFrame"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 67, 1}, // RaiseFrame
{TEXT("SM_BenchPlumbLine"), FVector(0.00, 22.00, 50.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 68, 0}, // RaiseFrame
{TEXT("SM_BenchSkinCut"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 68, 1}, // StitchUp
{TEXT("SM_BenchCutLine"), FVector(0.00, 0.00, 1.60), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 0, 69, 0}, // StitchUp
{TEXT("SM_BenchStitch"), FVector(-4.00, 0.00, 1.62), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 0, 69, 1}, // StitchUp
{TEXT("SM_BenchStitch"), FVector(-2.00, 0.00, 1.62), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 0, 70, 1}, // StitchUp
{TEXT("SM_BenchStitch"), FVector(0.00, 0.00, 1.62), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 0, 71, 1}, // StitchUp
{TEXT("SM_BenchStitch"), FVector(2.00, 0.00, 1.62), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 0, 72, 1}, // StitchUp
{TEXT("SM_BenchStitch"), FVector(4.00, 0.00, 1.62), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 0, 73, 1}, // StitchUp
{TEXT("SM_BenchSuturePoint"), FVector(-4.00, 0.00, 6.40), FQuat(0.00000, 0.00000, -0.50000, 0.86603), 1.0f, -1, 74, 3}, // StitchUp
{TEXT("SM_BenchTray"), FVector(15.00, -8.00, -0.40), FQuat(0.00000, 0.00000, 0.15643, 0.98769), 1.0f, -1, 77, 0}, // StitchUp
{TEXT("SM_BenchFurrow"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 77, 0}, // PlantRows
{TEXT("SM_BenchRowMark"), FVector(-24.00, -13.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 77, 1}, // PlantRows
{TEXT("SM_BenchPlanter"), FVector(-24.00, 0.00, 3.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 78, 2}, // PlantRows
{TEXT("SM_BenchSeedPotato"), FVector(-24.00, 29.00, -2.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 80, 1}, // PlantRows
{TEXT("SM_BenchSeedPotato"), FVector(-13.00, 29.00, -2.00), FQuat(0.00000, 0.00000, -0.34202, 0.93969), 1.0f, -1, 81, 1}, // PlantRows
{TEXT("SM_BenchSeedPotato"), FVector(-2.00, 29.00, -2.00), FQuat(0.00000, 0.00000, -0.64279, 0.76604), 1.0f, -1, 82, 1}, // PlantRows
{TEXT("SM_BenchSeedPotato"), FVector(9.00, 29.00, -2.00), FQuat(0.00000, 0.00000, -0.86603, 0.50000), 1.0f, -1, 83, 1}, // PlantRows
{TEXT("SM_BenchSeedPotato"), FVector(20.00, 29.00, -2.00), FQuat(0.00000, 0.00000, -0.98481, 0.17365), 1.0f, -1, 84, 1}, // PlantRows
{TEXT("SM_BenchGymMat"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 85, 0}, // Exercise
{TEXT("SM_BenchBarbell"), FVector(0.00, 0.00, 24.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 85, 2}, // Exercise
{TEXT("SM_BenchChest"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 87, 1}, // ChestCompressions
{TEXT("SM_BenchPressPad"), FVector(0.00, 0.00, 8.40), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 88, 1}, // ChestCompressions
{TEXT("SM_BenchDefib"), FVector(36.00, -16.00, 0.00), FQuat(0.00000, 0.00000, 0.13917, 0.99027), 1.0f, -1, 89, 0}, // ChestCompressions
{TEXT("SM_BenchFireRoom"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 89, 0}, // HoldHose
{TEXT("SM_BenchFire"), FVector(-38.00, -22.00, -40.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 89, 3}, // HoldHose
{TEXT("SM_BenchNozzle"), FVector(0.00, 62.00, -8.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 92, 1}, // HoldHose
{TEXT("SM_BenchSpray"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, 2, 93, 1}, // HoldHose
{TEXT("SM_BenchUnder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MopHall
{TEXT("SM_BenchTileMop"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MopHall
{TEXT("SM_BenchDirtMop"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MopHall
{TEXT("SM_BenchToolMop"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MopHall
{TEXT("SM_BenchUnder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // GrindEdges
{TEXT("SM_BenchTileGrind"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // GrindEdges
{TEXT("SM_BenchDirtGrind"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // GrindEdges
{TEXT("SM_BenchToolGrind"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // GrindEdges
{TEXT("SM_BenchUnder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // SearchRooms
{TEXT("SM_BenchTileSearch"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // SearchRooms
{TEXT("SM_BenchDirtSearch"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // SearchRooms
{TEXT("SM_BenchToolSearch"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // SearchRooms
{TEXT("SM_BenchUnder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MuckOut
{TEXT("SM_BenchTileMuck"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MuckOut
{TEXT("SM_BenchDirtMuck"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MuckOut
{TEXT("SM_BenchToolMuck"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // MuckOut
{TEXT("SM_BenchUnder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // PaintWalls
{TEXT("SM_BenchTilePaint"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // PaintWalls
{TEXT("SM_BenchDirtPaint"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // PaintWalls
{TEXT("SM_BenchToolPaint"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // PaintWalls
{TEXT("SM_BenchUnder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // DigFooting
{TEXT("SM_BenchTileDig"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // DigFooting
{TEXT("SM_BenchDirtDig"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // DigFooting
{TEXT("SM_BenchToolDig"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // DigFooting
{TEXT("SM_BenchUnder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // ShingleRoof
{TEXT("SM_BenchTileRoof"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // ShingleRoof
{TEXT("SM_BenchDirtRoof"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // ShingleRoof
{TEXT("SM_BenchToolRoof"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // ShingleRoof
{TEXT("SM_BenchDesk"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // CheckDelivery
{TEXT("SM_BenchClipboard"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // CheckDelivery
{TEXT("SM_BenchPen"), FVector(21.00, 9.00, 0.00), FQuat(0.00000, 0.00000, -0.60181, 0.79864), 1.0f, -1, 94, 0}, // CheckDelivery
{TEXT("SM_BenchMug"), FVector(-27.00, 7.00, 0.00), FQuat(0.00000, 0.00000, -0.90631, 0.42262), 1.0f, -1, 94, 0}, // CheckDelivery
{TEXT("SM_BenchDesk"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // Lesson
{TEXT("SM_BenchNotebook"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // Lesson
{TEXT("SM_BenchPencil"), FVector(21.00, 9.00, 0.00), FQuat(0.00000, 0.00000, -0.62932, 0.77715), 1.0f, -1, 94, 0}, // Lesson
{TEXT("SM_BenchMug"), FVector(-27.00, 7.00, 0.00), FQuat(0.00000, 0.00000, -0.90631, 0.42262), 1.0f, -1, 94, 0}, // Lesson
{TEXT("SM_BenchDesk"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // RingUp
{TEXT("SM_BenchNotebook"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // RingUp
{TEXT("SM_BenchCoins"), FVector(27.00, -3.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // RingUp
{TEXT("SM_BenchPen"), FVector(-22.00, 8.00, 0.00), FQuat(0.00000, 0.00000, -0.76604, 0.64279), 1.0f, -1, 94, 0}, // RingUp
{TEXT("SM_BenchDesk"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // FindLaw
{TEXT("SM_BenchFolder"), FVector(0.00, 0.00, 0.00), FQuat(0.00000, 0.00000, 0.00000, 1.00000), 1.0f, -1, 94, 0}, // FindLaw
{TEXT("SM_BenchStamp"), FVector(28.00, -6.00, 0.00), FQuat(0.00000, 0.00000, -0.17365, 0.98481), 1.0f, -1, 94, 0}, // FindLaw
{TEXT("SM_BenchPen"), FVector(-24.00, 8.00, 0.00), FQuat(0.00000, 0.00000, -0.76604, 0.64279), 1.0f, -1, 94, 0}, // FindLaw
#elif defined(BENCH_STAGES)
{FVector(-19.77, 51.70, 14.75), FVector(0.90, 1.00, -1.50), 36.0f, 57.11f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 0, 5}, // PickLock
{FVector(-11.55, 93.60, 10.88), FVector(-0.50, 0.00, -1.60), 38.0f, 95.07f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 5, 4}, // SetFurnace
{FVector(6.90, 93.60, 34.00), FVector(3.00, 0.00, -5.00), 42.0f, 101.5f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 9, 5}, // SetSaw
{FVector(-13.00, 119.60, 31.70), FVector(0.00, 0.00, 7.00), 42.0f, 122.8f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 14, 6}, // HangCabinets
{FVector(0.00, 75.40, 0.00), FVector(0.00, 0.00, 0.00), 40.0f, 75.4f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 20, 4}, // SetBone
{FVector(-14.08, 101.40, 15.78), FVector(3.60, 0.00, -0.60), 40.0f, 104.2f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 24, 12}, // CrackSafe
{FVector(-0.45, 35.28, 39.64), FVector(1.50, -0.60, 2.20), 40.0f, 51.89f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 36, 4}, // DigOut
{FVector(-6.00, 85.80, 6.22), FVector(-6.00, 0.00, -3.40), 42.0f, 86.34f, FVector(-20.00, -1.40, 14.00), FVector(20.00, -1.40, -14.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 40, 1}, // CutAlarm
{FVector(-6.00, 85.80, 6.22), FVector(-6.00, 0.00, -3.40), 42.0f, 86.34f, FVector(-20.00, -1.40, 14.00), FVector(20.00, -1.40, -14.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 41, 1}, // CutPower
{FVector(-6.00, 85.80, 4.92), FVector(-6.00, 0.00, -3.40), 42.0f, 86.2f, FVector(-20.00, -1.40, 14.00), FVector(20.00, -1.40, -14.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 42, 1}, // FixPins
{FVector(-6.00, 85.80, 6.22), FVector(-6.00, 0.00, -3.40), 42.0f, 86.34f, FVector(-20.00, -1.40, 14.00), FVector(20.00, -1.40, -14.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 43, 1}, // MendFence
{FVector(-6.00, 85.80, 4.92), FVector(-6.00, 0.00, -3.40), 42.0f, 86.2f, FVector(-20.00, -1.40, 14.00), FVector(20.00, -1.40, -14.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 44, 1}, // FixJunk
{FVector(-6.00, 85.80, 4.92), FVector(-6.00, 0.00, -3.40), 42.0f, 86.2f, FVector(-20.00, -1.40, 14.00), FVector(20.00, -1.40, -14.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 45, 1}, // WireRoom
{FVector(-12.00, 67.60, 42.22), FVector(1.00, 0.00, 6.60), 38.0f, 77.51f, FVector(-7.60, -0.40, 14.90), FVector(7.60, -0.40, 3.40), FVector(-4.60, 10.50, 2.85), FVector(4.60, 7.70, 2.85), 46, 6}, // BagUp
{FVector(-21.70, 98.80, 39.85), FVector(3.00, 0.00, 14.50), 38.0f, 104.9f, FVector(-10.00, 7.00, 17.20), FVector(10.00, 7.00, 3.20), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 52, 5}, // PourMetal
{FVector(-19.10, 96.20, 25.80), FVector(3.00, 0.00, 18.00), 38.0f, 99.01f, FVector(-9.60, 7.00, 28.60), FVector(9.60, 7.00, 1.60), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 57, 4}, // MilkCows
{FVector(-26.00, 119.60, 57.10), FVector(0.00, 0.00, 9.00), 38.0f, 131.5f, FVector(-31.00, 11.00, 17.60), FVector(31.00, 11.00, -2.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 61, 4}, // FillTruck
{FVector(-52.00, 135.20, 50.40), FVector(0.00, 0.00, 14.00), 40.0f, 149.4f, FVector(-44.00, 8.00, 45.00), FVector(44.00, 8.00, 15.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 65, 2}, // LoadLogs
{FVector(-19.40, 75.70, 71.05), FVector(4.00, -1.00, 14.50), 38.0f, 98.12f, FVector(-11.00, 0.00, 22.40), FVector(11.00, 0.00, 2.80), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 67, 5}, // FillSandbags
{FVector(-34.40, 119.60, 71.90), FVector(2.00, 0.00, 3.00), 38.0f, 142.7f, FVector(-37.00, 21.60, 7.20), FVector(37.00, 21.60, -3.40), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 72, 4}, // PourSlab
{FVector(-13.15, 62.40, 50.50), FVector(0.50, 0.00, 5.00), 40.0f, 78.42f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 76, 8}, // Cook
{FVector(-29.08, 83.20, 26.30), FVector(1.60, 0.00, -1.00), 40.0f, 92.78f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 84, 6}, // FixPipes
{FVector(37.80, 114.40, 18.20), FVector(4.00, 0.00, 0.00), 44.0f, 120.7f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 90, 3}, // FellTree
{FVector(-29.20, 80.30, 59.50), FVector(2.00, 1.00, 1.00), 40.0f, 103.4f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 93, 4}, // LayFloor
{FVector(-78.00, 338.00, 117.90), FVector(0.00, 0.00, 62.00), 42.0f, 351.4f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 97, 3}, // RaiseFrame
{FVector(-5.38, 33.80, 34.32), FVector(0.60, 0.00, 2.60), 40.0f, 46.74f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 100, 9}, // StitchUp
{FVector(-23.40, 85.80, 61.50), FVector(0.00, 0.00, 3.00), 42.0f, 106.4f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 109, 8}, // PlantRows
{FVector(-65.00, 247.00, 68.60), FVector(0.00, 0.00, 40.00), 44.0f, 257.0f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 117, 2}, // Exercise
{FVector(-29.80, 81.20, 75.60), FVector(4.00, -2.00, 8.00), 42.0f, 112.4f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 119, 3}, // ChestCompressions
{FVector(50.80, 166.40, 71.80), FVector(4.00, 0.00, -14.00), 44.0f, 193.0f, FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 122, 4}, // HoldHose
{FVector(0.00, 56.00, 92.00), FVector(0.00, 3.00, 0.00), 42.0f, 106.2f, FVector(-36.00, -24.00, 0.00), FVector(36.00, 24.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 126, 4}, // MopHall
{FVector(0.00, 56.00, 92.00), FVector(0.00, 3.00, 0.00), 42.0f, 106.2f, FVector(-36.00, -24.00, 0.00), FVector(36.00, 24.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 130, 4}, // GrindEdges
{FVector(0.00, 56.00, 92.00), FVector(0.00, 3.00, 0.00), 42.0f, 106.2f, FVector(-36.00, -24.00, 0.00), FVector(36.00, 24.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 134, 4}, // SearchRooms
{FVector(0.00, 56.00, 92.00), FVector(0.00, 3.00, 0.00), 42.0f, 106.2f, FVector(-36.00, -24.00, 0.00), FVector(36.00, 24.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 138, 4}, // MuckOut
{FVector(0.00, 56.00, 92.00), FVector(0.00, 3.00, 0.00), 42.0f, 106.2f, FVector(-36.00, -24.00, 0.00), FVector(36.00, 24.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 142, 4}, // PaintWalls
{FVector(0.00, 56.00, 92.00), FVector(0.00, 3.00, 0.00), 42.0f, 106.2f, FVector(-36.00, -24.00, 0.00), FVector(36.00, 24.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 146, 4}, // DigFooting
{FVector(0.00, 56.00, 92.00), FVector(0.00, 3.00, 0.00), 42.0f, 106.2f, FVector(-36.00, -24.00, 0.00), FVector(36.00, 24.00, 0.00), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 150, 4}, // ShingleRoof
{FVector(-5.50, 0.50, 76.00), FVector(-5.50, 0.40, 0.00), 42.0f, 76.0f, FVector(-16.80, -11.00, 0.75), FVector(16.80, 12.20, 0.75), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 154, 4}, // CheckDelivery
{FVector(-5.50, 0.50, 76.00), FVector(-5.50, 0.40, 0.00), 42.0f, 76.0f, FVector(-16.80, -11.00, 0.75), FVector(16.80, 12.20, 0.75), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 158, 4}, // Lesson
{FVector(-5.50, 0.50, 76.00), FVector(-5.50, 0.40, 0.00), 42.0f, 76.0f, FVector(-16.80, -11.00, 0.75), FVector(16.80, 12.20, 0.75), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 162, 4}, // RingUp
{FVector(-5.50, 0.50, 76.00), FVector(-5.50, 0.40, 0.00), 42.0f, 76.0f, FVector(-16.80, -11.00, 0.75), FVector(16.80, 12.20, 0.75), FVector(0.00, 0.00, 0.00), FVector(0.00, 0.00, 0.00), 166, 4}, // FindLaw
#elif defined(BENCH_TASKS)
case Town::Task::PickLock: return 0;
case Town::Task::SetFurnace: return 1;
case Town::Task::SetSaw: return 2;
case Town::Task::HangCabinets: return 3;
case Town::Task::SetBone: return 4;
case Town::Task::CrackSafe: return 5;
case Town::Task::DigOut: return 6;
case Town::Task::CutAlarm: return 7;
case Town::Task::CutPower: return 8;
case Town::Task::FixPins: return 9;
case Town::Task::MendFence: return 10;
case Town::Task::FixJunk: return 11;
case Town::Task::WireRoom: return 12;
case Town::Task::BagUp: return 13;
case Town::Task::PourMetal: return 14;
case Town::Task::MilkCows: return 15;
case Town::Task::FillTruck: return 16;
case Town::Task::LoadLogs: return 17;
case Town::Task::FillSandbags: return 18;
case Town::Task::PourSlab: return 19;
case Town::Task::Cook: return 20;
case Town::Task::FixPipes: return 21;
case Town::Task::FellTree: return 22;
case Town::Task::LayFloor: return 23;
case Town::Task::RaiseFrame: return 24;
case Town::Task::StitchUp: return 25;
case Town::Task::PlantRows: return 26;
case Town::Task::Exercise: return 27;
case Town::Task::ChestCompressions: return 28;
case Town::Task::HoldHose: return 29;
case Town::Task::MopHall: return 30;
case Town::Task::GrindEdges: return 31;
case Town::Task::SearchRooms: return 32;
case Town::Task::MuckOut: return 33;
case Town::Task::PaintWalls: return 34;
case Town::Task::DigFooting: return 35;
case Town::Task::ShingleRoof: return 36;
case Town::Task::CheckDelivery: case Town::Task::StockShelves: case Town::Task::EmptyBins: case Town::Task::LockUp: case Town::Task::ReadCharts: case Town::Task::DeliverTrays: case Town::Task::SizeUpScene: case Town::Task::HandOver: case Town::Task::GearUp: case Town::Task::MixFeed: case Town::Task::CountHerd: case Town::Task::GradePotatoes: case Town::Task::ScaleLogs: case Town::Task::GradeBoards: case Town::Task::PickTree: case Town::Task::FirstAid: case Town::Task::WriteReport: case Town::Task::TakeStatement: return 37;
case Town::Task::Lesson: case Town::Task::Exam: case Town::Task::ShelveBooks: case Town::Task::SortReturns: case Town::Task::HelpReader: return 38;
case Town::Task::RingUp: case Town::Task::HandShoes: case Town::Task::WorkCounter: case Town::Task::AnswerCalls: return 39;
case Town::Task::FindLaw: case Town::Task::DigRecords: case Town::Task::CheckPapers: return 40;
#endif
