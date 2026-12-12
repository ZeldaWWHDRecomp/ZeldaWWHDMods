#include "tracker.h"
#include "game_state.h"
#include "inventory.h"
#include "equipment.h"
#include "file_writer.h"
#include "checks.h"
#include "flag_watch.h"
#include "byte_rules.h"
#include "wwhd_guest.h"

static bool inventory_changed(
    const TrackerInventory* current,
    const TrackerInventory* previous
) {
    return
        current->telescope != previous->telescope ||
        current->sail != previous->sail ||
        current->wind_waker != previous->wind_waker ||
        current->grappling_hook != previous->grappling_hook ||
        current->spoils_bag != previous->spoils_bag ||
        current->boomerang != previous->boomerang ||
        current->deku_leaf != previous->deku_leaf ||
        current->tingle_bottle != previous->tingle_bottle ||
        current->picto_box != previous->picto_box ||
        current->iron_boots != previous->iron_boots ||
        current->magic_armor != previous->magic_armor ||
        current->bait_bag != previous->bait_bag ||
        current->heros_bow != previous->heros_bow ||
        current->bombs != previous->bombs ||
        current->delivery_bag != previous->delivery_bag ||
        current->hookshot != previous->hookshot ||
        current->skull_hammer != previous->skull_hammer;
}

static bool equipment_changed(
    const TrackerEquipment* current,
    const TrackerEquipment* previous
) {
    return
        current->sword_level != previous->sword_level ||
        current->shield_level != previous->shield_level;
}

void tracker_update(void) {
    static TrackerGameState state;
    static TrackerInventory inventory;
    static TrackerEquipment equipment;

    static TrackerInventory last_exported_inventory;
    static TrackerEquipment last_exported_equipment;


    static unsigned int last_exported_health = 0xFFFF;
    static unsigned int last_exported_max_health = 0xFFFF;
    static unsigned int last_exported_rupees = 0xFFFF;




    static int was_connected = 0;
    static int has_exported_state = 0;
    static int last_exported_inventory_valid = 0;
    static int last_exported_equipment_valid = 0;

    static unsigned int last_checks_revision = 0xFFFFFFFFu;

    /* Work out which checks the held items open up (cheap unless the items changed). */
    flag_watch_update();
    byte_rules_update();
    checks_update();
    if (checks_loaded() && checks_revision() != last_checks_revision) {
        if (file_writer_write_checks()) {
            last_checks_revision = checks_revision();
        } else {
            wwhd_log_int("Checks JSON write failed", 1);
        }
    }

    /* Read the current game state. */
    if (!game_state_read(&state)) {
        if (was_connected) {
            file_writer_write_disconnected();

            was_connected = 0;
            has_exported_state = 0;
        }

        return;
    }

    /* Read inventory and equipment. */
    bool inventory_valid = inventory_read(&inventory);
    bool equipment_valid = equipment_read(&equipment);

    /* Check whether the game state has changed since the last export. */
    bool state_changed =
        !has_exported_state ||
        state.current_health != last_exported_health ||
        state.maximum_health != last_exported_max_health ||
        state.rupees != last_exported_rupees;

    bool inventory_state_changed =
        !has_exported_state ||
        inventory_valid != last_exported_inventory_valid ||
        (inventory_valid &&
         inventory_changed(&inventory, &last_exported_inventory));

    bool equipment_state_changed =
        !has_exported_state ||
        equipment_valid != last_exported_equipment_valid ||
        (equipment_valid &&
         equipment_changed(&equipment, &last_exported_equipment));

    /* Write JSON whenever something changes. */
    if (state_changed ||
        inventory_state_changed ||
        equipment_state_changed) {

        int write_success = file_writer_write(
            &state,
            &inventory,
            inventory_valid,
            &equipment,
            equipment_valid
        );

        if (write_success) {
            wwhd_log_int("JSON write successful", 1);

            was_connected = 1;
            has_exported_state = 1;

            last_exported_health = state.current_health;
            last_exported_max_health = state.maximum_health;
            last_exported_rupees = state.rupees;

            last_exported_inventory_valid = inventory_valid;
            last_exported_equipment_valid = equipment_valid;

            if (inventory_valid) {
                last_exported_inventory = inventory;
            }

            if (equipment_valid) {
                last_exported_equipment = equipment;
            }
        } else {
            wwhd_log_int("JSON write failed", 1);
        }
    }
}
