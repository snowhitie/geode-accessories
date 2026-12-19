/*
 * Accessories — Geode 6.1.0 / Geometry Dash 2.2091
 * Developer: Snowhitie
 * Customizable player-icon accessories with ZIP import/export and per-part settings.
 */

#include "common.hpp"
#include "json.hpp"
#include "filesystem.hpp"
#include "ui_helpers.hpp"
#include "accessory_data.hpp"
#include "accessory_manager.hpp"
#include "accessory_nodes.hpp"
#include "player_hook.hpp"
#include "accessories_popup.hpp"
#include "garage_hook.hpp"

// Load settings once at mod startup.
$execute {
    AccessoryManager::get()->load();
    AccessoryManager::get()->scanAccessories();
}
