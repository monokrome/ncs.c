#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Known field hash -> name mappings from ncs_field_hashes.c */
typedef struct {
    uint32_t hash;
    const char *name;
} known_mapping_t;

static const known_mapping_t known_mappings[] = {
    {0xb9035000U, "TargetMode"},
    {0x9232bc00U, "ItemType"},
    {0x3c10e800U, "ClassName"},
    {0x891fb400U, "AssetPath"},
    {0x1e14f000U, "PartType"},
    {0x7d2e0c00U, "Manufacturer"},
    {0xe91f6000U, "Rarity"},
    {0x8b2d1400U, "Weight"},
    {0x76391400U, "BaseValue"},
    {0xa0252800U, "MaxStackSize"},
    {0xf6218000U, "bAutoActivate"},
    {0x5d23dc00U, "bDropOnDeath"},
    {0x8831f000U, "InventorySlot"},
    {0xcd2f9400U, "UIStatPriority"},
    {0x4c23e000U, "bCanDrop"},
    {0x7f36a800U, "ItemPoolList"},
    {0x2039d000U, "BalancedItems"},
    {0x9e3ce800U, "Probability"},
    {0xa5266800U, "NumInstances"},
};

/* CRC32 (standard polynomial) */
uint32_t crc32(const char *str) {
    uint32_t crc = 0xFFFFFFFF;
    while (*str) {
        crc ^= (uint8_t)(*str++);
        for (int i = 0; i < 8; i++) {
            crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
        }
    }
    return ~crc;
}

/* FNV-1a 32-bit */
uint32_t fnv1a_32(const char *str) {
    uint32_t hash = 0x811c9dc5;
    while (*str) {
        hash ^= (uint8_t)(*str++);
        hash *= 0x01000193;
    }
    return hash;
}

/* DJB2 */
uint32_t djb2(const char *str) {
    uint32_t hash = 5381;
    while (*str) {
        hash = ((hash << 5) + hash) + (uint8_t)(*str++);
    }
    return hash;
}

/* SDBM */
uint32_t sdbm(const char *str) {
    uint32_t hash = 0;
    while (*str) {
        hash = (uint8_t)(*str++) + (hash << 6) + (hash << 16) - hash;
    }
    return hash;
}

/* MurmurHash3 32-bit (simplified) */
uint32_t murmur3_32(const char *str) {
    const uint32_t c1 = 0xcc9e2d51;
    const uint32_t c2 = 0x1b873593;
    const uint32_t seed = 0;

    uint32_t hash = seed;
    const uint8_t *data = (const uint8_t *)str;
    int len = strlen(str);
    int nblocks = len / 4;

    for (int i = 0; i < nblocks; i++) {
        uint32_t k = *(uint32_t*)(data + i * 4);
        k *= c1;
        k = (k << 15) | (k >> 17);
        k *= c2;
        hash ^= k;
        hash = (hash << 13) | (hash >> 19);
        hash = hash * 5 + 0xe6546b64;
    }

    /* Tail */
    const uint8_t *tail = data + nblocks * 4;
    uint32_t k = 0;
    switch (len & 3) {
        case 3: k ^= tail[2] << 16;
        case 2: k ^= tail[1] << 8;
        case 1: k ^= tail[0];
                k *= c1; k = (k << 15) | (k >> 17); k *= c2; hash ^= k;
    }

    hash ^= len;
    hash ^= hash >> 16;
    hash *= 0x85ebca6b;
    hash ^= hash >> 13;
    hash *= 0xc2b2ae35;
    hash ^= hash >> 16;

    return hash;
}

/* Unreal Engine CityHash64 (truncated to 32-bit) */
uint32_t cityhash_variant(const char *str) {
    /* Simplified version - UE might use a specific variant */
    uint32_t hash = 0;
    int len = strlen(str);

    for (int i = 0; i < len; i++) {
        hash = hash * 37 + (uint8_t)str[i];
    }

    return hash;
}

/* Test with various transformations */
void test_algorithm(const char *algo_name, uint32_t (*hash_func)(const char*)) {
    int matches = 0;
    int total = sizeof(known_mappings) / sizeof(known_mappings[0]);

    printf("\n=== Testing: %s ===\n", algo_name);

    for (int i = 0; i < total; i++) {
        const char *name = known_mappings[i].name;
        uint32_t expected = known_mappings[i].hash;

        /* Try various transformations */
        uint32_t hash_lower = hash_func(name);

        /* Try uppercase */
        char upper[256];
        for (int j = 0; name[j]; j++) {
            upper[j] = (name[j] >= 'a' && name[j] <= 'z') ? name[j] - 32 : name[j];
        }
        upper[strlen(name)] = 0;
        uint32_t hash_upper = hash_func(upper);

        if (hash_lower == expected || hash_upper == expected) {
            printf("  ✓ %s: 0x%08x (expected 0x%08x)\n", name, hash_lower, expected);
            matches++;
        } else if ((hash_lower & 0xFFFFFF00) == (expected & 0xFFFFFF00)) {
            printf("  ~ %s: 0x%08x vs 0x%08x (high bytes match)\n", name, hash_lower, expected);
        }
    }

    printf("Matches: %d/%d (%.1f%%)\n", matches, total, (matches * 100.0) / total);
}

int main() {
    printf("Testing hash algorithms against known NCS field mappings\n");
    printf("=========================================================\n");

    test_algorithm("CRC32", crc32);
    test_algorithm("FNV-1a", fnv1a_32);
    test_algorithm("DJB2", djb2);
    test_algorithm("SDBM", sdbm);
    test_algorithm("MurmurHash3", murmur3_32);
    test_algorithm("CityHash (variant)", cityhash_variant);

    /* Also check if there's a simple pattern */
    printf("\n=== Pattern Analysis ===\n");
    for (int i = 0; i < 5; i++) {
        printf("0x%08x: %s (len=%zu)\n",
               known_mappings[i].hash,
               known_mappings[i].name,
               strlen(known_mappings[i].name));
    }

    return 0;
}
