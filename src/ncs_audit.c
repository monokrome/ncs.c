/* File access audit logging for NCS parser
 *
 * Tracks which byte ranges are read during parsing and reports
 * unread regions to help identify unknown/unparsed sections.
 */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Maximum number of read ranges to track */
#define MAX_AUDIT_RANGES 10000

typedef struct {
    size_t offset;
    size_t length;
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

/* Record a read operation */
void ncs_audit_record_read(size_t offset, size_t length) {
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
    g_audit.count++;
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

        /* Check if ranges overlap or are adjacent */
        if (next->offset <= current_end) {
            /* Merge: extend current range if needed */
            if (next_end > current_end) {
                current->length = next_end - current->offset;
            }
        } else {
            /* No overlap: move to next write position */
            write_idx++;
            g_audit.ranges[write_idx] = *next;
        }
    }

    g_audit.count = write_idx + 1;
}

/* Print audit report showing unread byte ranges */
void ncs_audit_report(size_t file_size) {
    if (!g_audit.enabled || !g_audit.ranges) return;

    printf("\n=== File Access Audit Report ===\n");
    printf("File size: %zu bytes (0x%zx)\n", file_size, file_size);
    printf("Read operations: %zu\n\n", g_audit.count);

    /* Merge overlapping ranges */
    merge_ranges();

    printf("Merged read ranges: %zu\n", g_audit.count);

    /* Calculate total bytes read */
    size_t total_read = 0;
    for (size_t i = 0; i < g_audit.count; i++) {
        total_read += g_audit.ranges[i].length;
    }

    printf("Total bytes read: %zu / %zu (%.1f%%)\n\n",
           total_read, file_size,
           (total_read * 100.0) / file_size);

    /* Find and report unread gaps */
    printf("=== Unread Byte Ranges ===\n");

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
