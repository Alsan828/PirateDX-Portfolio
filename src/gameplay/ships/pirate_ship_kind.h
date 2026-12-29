#pragma once

// A transient hull choice. Normal voyages retain the original Adventurer.
enum class ShipHullKind { Adventurer, Warship };
inline ShipHullKind g_ownShipHullKind = ShipHullKind::Adventurer;
inline bool OwnShipIsWarship() { return g_ownShipHullKind == ShipHullKind::Warship; }
