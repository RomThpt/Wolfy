#pragma once

#include "ChatApp.h"
#include "FocusApp.h"
#include "FskApp.h"
#include "GamesApp.h"
#include "HidApp.h"
#include "HomeApp.h"
#include "LibraryApp.h"
#include "LoRaWanApp.h"
#include "MeshApp.h"
#include "MeshtasticApp.h"
#include "MotionApp.h"
#include "MusicApp.h"
#include "PairApp.h"
#include "RadioSettingsApp.h"
#include "ScopeApp.h"
#include "SensorsApp.h"
#include "SystemApp.h"
#include "UpdateApp.h"
#include "WalkieApp.h"

namespace wolfy {

// Append only. The settings record stores each tool's registration ID.
using NativeApps = NativeRegistry<SystemApp, FocusApp, MotionApp, GamesApp, ScopeApp, SensorsApp,
                                  AirMouseApp, MediaApp, WalkieApp, LibraryApp, UpdateApp, MusicApp, FskApp,
                                  HomeApp, LoRaWanApp, ChatApp, MeshApp, RadioSettingsApp, PairApp,
                                  MeshtasticApp>;

} // namespace wolfy
