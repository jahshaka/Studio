#pragma once
#include "jahshaka/engine/Engine.h"

/// THE PHOTON VIEWS STUDIO OFFERS (world.setPhotonView, the View Options menu, F7), one table: the engine's enum
/// still holds the old module's own pictures (the voxels, the field's probes, the two hit readings) until it leaves.
struct PhotonViewRow { jahshaka::engine::PhotonView view = jahshaka::engine::PhotonView::Off; const char *name = nullptr, *label = nullptr; };
inline constexpr PhotonViewRow kPhotonViewRows[] = {
    { jahshaka::engine::PhotonView::Off,          "off",          "Off" },
    { jahshaka::engine::PhotonView::Cards,        "cards",        "Cards" },
    { jahshaka::engine::PhotonView::ScreenProbes, "screenProbes", "Screen Probes" },
    { jahshaka::engine::PhotonView::Diffuse,      "diffuse",      "Diffuse GI Only (Opaque Surfaces)" },
    { jahshaka::engine::PhotonView::Reflections,  "reflections",  "Reflections Only (Opaque Surfaces)" },
};
