/* Field hash to name mappings for NCS files
 *
 * These mappings were discovered through analysis of binary data
 * and correlation with game behavior.
 *
 * To add new mappings:
 * 1. Find the hash in TSV output (column 5)
 * 2. Determine the field name from context/game data
 * 3. Add case statement below
 */

#include <stdint.h>
#include <stddef.h>
#include "ncs.h"

const char* ncs_get_field_name(const ncs_file_t *ncs, uint32_t hash) {
    /* Try lookup table first if available */
    if (ncs && ncs->lookup_table.count > 0) {
        size_t table_index;
        if (ncs_lookup_field_hash(ncs, hash, &table_index) == 0) {
            /* Found in lookup table - use formula: string_index = table_index × 578
             * Verified with hash 0x69035000 → table[4] → string[2312] = "basetype"
             */
            size_t string_index = table_index * 578;

            if (string_index < ncs->strings.count &&
                ncs->strings.strings[string_index] &&
                ncs->strings.strings[string_index][0] != '\0') {
                return ncs->strings.strings[string_index];
            }
        }
    }

    /* Fall back to hardcoded mappings */
    switch (hash) {
        /* Core field mappings */
        case 0xb9035000U: return "TargetMode";
        case 0x9232bc00U: return "ItemType";
        case 0x3c10e800U: return "ClassName";
        case 0x891fb400U: return "AssetPath";
        case 0x1e14f000U: return "PartType";
        case 0x7d2e0c00U: return "Manufacturer";
        case 0xe91f6000U: return "Rarity";
        case 0x8b2d1400U: return "Weight";
        case 0x76391400U: return "BaseValue";
        case 0xa0252800U: return "MaxStackSize";
        case 0xf6218000U: return "bAutoActivate";
        case 0x5d23dc00U: return "bDropOnDeath";
        case 0x8831f000U: return "InventorySlot";
        case 0xcd2f9400U: return "UIStatPriority";
        case 0x4c23e000U: return "bCanDrop";
        case 0x7f36a800U: return "ItemPoolList";
        case 0x2039d000U: return "BalancedItems";
        case 0x9e3ce800U: return "Probability";
        case 0xa5266800U: return "NumInstances";

        /* Audio/Wwise field mappings */
        case 0x00400270U: return "workunit";
        case 0x02c00008U: return "audio_event";
        case 0x03e00004U: return "audio_event";
        case 0x0400190eU: return "wwisename";
        case 0x04389700U: return "audio_event";
        case 0x0438d900U: return "audio_event";
        case 0x07800350U: return "wwisename";
        case 0x080e9100U: return "audio_event";
        case 0x0f000420U: return "audio_event";
        case 0x0f800010U: return "wwisename";
        case 0x0f800011U: return "audio_event";
        case 0x0f800012U: return "workunit";
        case 0x0f800013U: return "audio_event";
        case 0x0f800014U: return "audio_event";
        case 0x1e000840U: return "workunit";
        case 0x1f000020U: return "audio_event";
        case 0x1f000025U: return "audio_event";
        case 0x1f000026U: return "audio_event";
        case 0x1f000027U: return "audio_event";
        case 0x281f8c37U: return "workunit";
        case 0x3e00004cU: return "wwisename";
        case 0x3e000050U: return "wwisename";
        case 0x40019019U: return "audio_event";
        case 0x49846841U: return "wwisename";
        case 0x78002137U: return "wwisename";
        case 0x7800213eU: return "audio_event";
        case 0x7a000a40U: return "wwisename";
        case 0x7c000088U: return "audio_event";
        case 0x800326f6U: return "audio_event";
        case 0x98c070a9U: return "audio_event";
        case 0xf0004241U: return "audio_event";
        case 0xf4001480U: return "wwisename";
        case 0xf8000118U: return "workunit";
        case 0xf8000141U: return "workunit";

        /* Inventory field mappings */
        case 0x06c28003U: return "basetype";
        case 0x194bd3a6U: return "basetype";
        case 0x23800310U: return "constant";
        case 0x25400115U: return "structtype";
        case 0x69035000U: return "basetype";
        case 0x7b24ae10U: return "criterionmethod";
        case 0xa42c3c00U: return "basetype";
        case 0xafc9bc00U: return "body";
        case 0xc42c035fU: return "basetype";
        case 0xe000c414U: return "constant";

        /* ItemPoolList and GbxActorPart field mappings */
        case 0x00211003U: return "handle";
        case 0x00963000U: return "gbxactorpart";
        case 0x0021f002U: return "handle";
        case 0x0cc00107U: return "value";
        case 0x1b40011eU: return "description";
        case 0x344854ccU: return "value";
        case 0x42e006c4U: return "itempoollist";
        case 0x47c001a4U: return "gbxactorpart";
        case 0x484001a4U: return "gbxactorpart";
        case 0x50a222a2U: return "gbxactorpart";
        case 0x50a262a2U: return "gbxactorpart";
        case 0x50cb22a2U: return "gbxactorpart";
        case 0x50d162a2U: return "gbxactorpart";
        case 0x60a222a3U: return "gbxactorpart";
        case 0x60baa2a3U: return "gbxactorpart";
        case 0xc0a222a3U: return "tagname";
        case 0xf881e879U: return "gbxactorpart";

        /* Add more mappings here as they are discovered */

        default: return NULL;
    }
}
