/* File access audit logging for NCS parser
 *
 * Tracks which byte ranges are PARSED (successfully extracted meaningful
 * data from) with confidence levels indicating how well we understand them.
 *
 * This module is only compiled when NCS_ENABLE_AUDIT, DEBUG, or !NDEBUG is defined.
 */

#include "ncs.h"

#if NCS_AUDIT_AVAILABLE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Maximum number of parsed ranges to track */
#define MAX_AUDIT_RANGES 10000

/* Use the public API types defined in ncs.h */

typedef struct {
    size_t offset;
    size_t length;
    ncs_confidence_t confidence;
    char description[64];     /* What we parsed here */
} audit_range_t;

typedef struct {
    audit_range_t *ranges;
    size_t count;
    size_t capacity;
    int enabled;
} audit_log_t;

static audit_log_t g_audit = {NULL, 0, 0, 0};

/* Enable audit logging */
void ncs_audit_enable(void) {
    if (!g_audit.ranges) {
        g_audit.capacity = MAX_AUDIT_RANGES;
        g_audit.ranges = calloc(g_audit.capacity, sizeof(audit_range_t));
    }
    g_audit.count = 0;
    g_audit.enabled = 1;
}

/* Disable audit logging */
void ncs_audit_disable(void) {
    g_audit.enabled = 0;
}

/* Check if audit logging is enabled */
int ncs_audit_is_enabled(void) {
    return g_audit.enabled;
}

/* Record a parsed range with confidence level */
void ncs_audit_record_parse(size_t offset, size_t length,
                           ncs_confidence_t confidence, const char *description) {
    if (!g_audit.enabled || !g_audit.ranges) return;
    if (length == 0) return;

    if (g_audit.count >= g_audit.capacity) {
        /* Reallocate if needed */
        size_t new_capacity = g_audit.capacity * 2;
        audit_range_t *new_ranges = realloc(g_audit.ranges,
                                            new_capacity * sizeof(audit_range_t));
        if (!new_ranges) return;
        g_audit.ranges = new_ranges;
        g_audit.capacity = new_capacity;
    }

    g_audit.ranges[g_audit.count].offset = offset;
    g_audit.ranges[g_audit.count].length = length;
    g_audit.ranges[g_audit.count].confidence = confidence;

    /* Copy description safely */
    strncpy(g_audit.ranges[g_audit.count].description,
            description ? description : "unknown",
            sizeof(g_audit.ranges[g_audit.count].description) - 1);
    g_audit.ranges[g_audit.count].description[63] = '\0';

    g_audit.count++;
}

/* Legacy function for backwards compatibility - use LOW confidence */
void ncs_audit_record_read(size_t offset, size_t length) {
    ncs_audit_record_parse(offset, length, NCS_CONFIDENCE_LOW, "read");
}

/* Compare function for qsort */
static int compare_ranges(const void *a, const void *b) {
    const audit_range_t *ra = (const audit_range_t *)a;
    const audit_range_t *rb = (const audit_range_t *)b;
    if (ra->offset < rb->offset) return -1;
    if (ra->offset > rb->offset) return 1;
    return 0;
}

/* Merge overlapping ranges */
static void merge_ranges(void) {
    if (g_audit.count <= 1) return;

    /* Sort ranges by offset */
    qsort(g_audit.ranges, g_audit.count, sizeof(audit_range_t), compare_ranges);

    /* Merge overlapping/adjacent ranges */
    size_t write_idx = 0;
    for (size_t read_idx = 1; read_idx < g_audit.count; read_idx++) {
        audit_range_t *current = &g_audit.ranges[write_idx];
        audit_range_t *next = &g_audit.ranges[read_idx];

        size_t current_end = current->offset + current->length;
        size_t next_end = next->offset + next->length;

        /* Check if ranges overlap (not just adjacent) */
        if (next->offset < current_end) {
            /* Merge: extend current range if needed */
            if (next_end > current_end) {
                current->length = next_end - current->offset;
            }
            /* Take the LOWER confidence when merging */
            if (next->confidence < current->confidence) {
                current->confidence = next->confidence;
                strncpy(current->description, next->description, 63);
                current->description[63] = '\0';
            }
        } else {
            /* No overlap: move to next write position */
            write_idx++;
            g_audit.ranges[write_idx] = *next;
        }
    }

    g_audit.count = write_idx + 1;
}

static const char* confidence_name(ncs_confidence_t conf) {
    switch (conf) {
        case NCS_CONFIDENCE_NONE: return "NONE";
        case NCS_CONFIDENCE_VERY_LOW: return "VERY_LOW";
        case NCS_CONFIDENCE_LOW: return "LOW";
        case NCS_CONFIDENCE_MEDIUM: return "MEDIUM";
        case NCS_CONFIDENCE_HIGH: return "HIGH";
        default: return "UNKNOWN";
    }
}

/* Print audit report showing parsed ranges with confidence */
void ncs_audit_report(size_t file_size) {
    if (!g_audit.enabled || !g_audit.ranges) return;

    printf("\n=== Parse Coverage Audit Report ===\n");
    printf("File size: %zu bytes (0x%zx)\n", file_size, file_size);
    printf("Parse operations: %zu\n\n", g_audit.count);

    /* Merge overlapping ranges */
    merge_ranges();

    printf("Merged parse ranges: %zu\n\n", g_audit.count);

    /* Calculate bytes by confidence level */
    size_t bytes_by_confidence[5] = {0};
    size_t total_parsed = 0;

    for (size_t i = 0; i < g_audit.count; i++) {
        size_t len = g_audit.ranges[i].length;
        bytes_by_confidence[g_audit.ranges[i].confidence] += len;
        total_parsed += len;
    }

    printf("=== Parsed Bytes by Confidence Level ===\n");
    printf("  HIGH       : %6zu bytes (%5.1f%%) - Fully understood\n",
           bytes_by_confidence[NCS_CONFIDENCE_HIGH],
           (bytes_by_confidence[NCS_CONFIDENCE_HIGH] * 100.0) / file_size);
    printf("  MEDIUM     : %6zu bytes (%5.1f%%) - Good understanding\n",
           bytes_by_confidence[NCS_CONFIDENCE_MEDIUM],
           (bytes_by_confidence[NCS_CONFIDENCE_MEDIUM] * 100.0) / file_size);
    printf("  LOW        : %6zu bytes (%5.1f%%) - Basic extraction\n",
           bytes_by_confidence[NCS_CONFIDENCE_LOW],
           (bytes_by_confidence[NCS_CONFIDENCE_LOW] * 100.0) / file_size);
    printf("  VERY_LOW   : %6zu bytes (%5.1f%%) - Barely understood\n",
           bytes_by_confidence[NCS_CONFIDENCE_VERY_LOW],
           (bytes_by_confidence[NCS_CONFIDENCE_VERY_LOW] * 100.0) / file_size);
    printf("  -----------\n");
    printf("  Total parsed: %zu / %zu (%.1f%%)\n\n",
           total_parsed, file_size,
           (total_parsed * 100.0) / file_size);

    /* Show parsed ranges with descriptions */
    printf("=== Parsed Ranges ===\n");
    for (size_t i = 0; i < g_audit.count && i < 20; i++) {
        printf("  0x%06zx - 0x%06zx (%6zu bytes) [%8s] %s\n",
               g_audit.ranges[i].offset,
               g_audit.ranges[i].offset + g_audit.ranges[i].length,
               g_audit.ranges[i].length,
               confidence_name(g_audit.ranges[i].confidence),
               g_audit.ranges[i].description);
    }
    if (g_audit.count > 20) {
        printf("  ... (%zu more ranges)\n", g_audit.count - 20);
    }
    printf("\n");

    /* Find and report unparsed gaps */
    printf("=== Unparsed Byte Ranges ===\n");

    size_t gap_count = 0;
    size_t total_unread = 0;

    /* Check for gap at start of file */
    if (g_audit.count == 0 || g_audit.ranges[0].offset > 0) {
        size_t gap_end = (g_audit.count > 0) ? g_audit.ranges[0].offset : file_size;
        printf("  0x%06zx - 0x%06zx (%6zu bytes) - Start of file\n",
               (size_t)0, gap_end, gap_end);
        gap_count++;
        total_unread += gap_end;
    }

    /* Check for gaps between ranges */
    for (size_t i = 0; i < g_audit.count - 1; i++) {
        size_t range_end = g_audit.ranges[i].offset + g_audit.ranges[i].length;
        size_t next_start = g_audit.ranges[i + 1].offset;

        if (next_start > range_end) {
            size_t gap_size = next_start - range_end;
            printf("  0x%06zx - 0x%06zx (%6zu bytes) - Gap %zu\n",
                   range_end, next_start, gap_size, gap_count + 1);
            gap_count++;
            total_unread += gap_size;
        }
    }

    /* Check for gap at end of file */
    if (g_audit.count > 0) {
        size_t last_end = g_audit.ranges[g_audit.count - 1].offset +
                          g_audit.ranges[g_audit.count - 1].length;
        if (last_end < file_size) {
            size_t gap_size = file_size - last_end;
            printf("  0x%06zx - 0x%06zx (%6zu bytes) - End of file\n",
                   last_end, file_size, gap_size);
            gap_count++;
            total_unread += gap_size;
        }
    }

    if (gap_count == 0) {
        printf("  (No unread ranges - entire file was parsed)\n");
    } else {
        printf("\nSummary:\n");
        printf("  Unread gaps: %zu\n", gap_count);
        printf("  Unread bytes: %zu / %zu (%.1f%%)\n",
               total_unread, file_size,
               (total_unread * 100.0) / file_size);
    }

    printf("\n");
}

/* Clean up audit log */
void ncs_audit_cleanup(void) {
    if (g_audit.ranges) {
        free(g_audit.ranges);
        g_audit.ranges = NULL;
    }
    g_audit.count = 0;
    g_audit.capacity = 0;
    g_audit.enabled = 0;
}

#endif /* NCS_AUDIT_AVAILABLE */
