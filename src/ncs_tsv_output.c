/**
 * TSV (Tab-Separated Values) Output for NCS Files
 *
 * Exports parsed NCS data to TSV format for analysis in spreadsheets/databases
 */

#include "ncs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    FILE *file;
    int depth;
    int object_id;
    const ncs_file_t *ncs;
} tsv_context_t;

static uint32_t read_u32_le(const uint8_t *data, size_t pos) {
    return (uint32_t)data[pos] |
           ((uint32_t)data[pos + 1] << 8) |
           ((uint32_t)data[pos + 2] << 16) |
           ((uint32_t)data[pos + 3] << 24);
}

static void tsv_write_header(FILE *f, const ncs_file_t *ncs) {
    fprintf(f, "# NCS File: %s\n", ncs->header.type_name);
    fprintf(f, "# Format: %s\n", ncs->header.format_code);
    fprintf(f, "# Objects: %zu tags\n", ncs->binary.tag_count);
    fprintf(f, "#\n");
    fprintf(f, "object_id\tdepth\ttag_offset\ttag_type\tfield_hash\tfield_name\tvalue_type\tvalue\n");
}

/* Field name lookup now centralized in ncs_field_hashes.c */

static void parse_string_type(const char *value, char *type_out, size_t type_size,
                               char *value_out, size_t value_size) {
    if (!value || !type_out || !value_out) return;

    const char *quote = strchr(value, '\'');
    if (quote && quote > value) {
        size_t type_len = quote - value;
        if (type_len < type_size) {
            memcpy(type_out, value, type_len);
            type_out[type_len] = '\0';

            size_t val_len = strlen(quote + 1);
            if (val_len > 0 && quote[val_len] == '\'') {
                val_len--;
            }
            if (val_len < value_size) {
                memcpy(value_out, quote + 1, val_len);
                value_out[val_len] = '\0';
                return;
            }
        }
    }

    type_out[0] = '\0';
    strncpy(value_out, value, value_size - 1);
    value_out[value_size - 1] = '\0';
}

static void tsv_write_tag_a(tsv_context_t *ctx, size_t offset) {
    const uint8_t *data = ctx->ncs->data;

    if (offset + 6 > ctx->ncs->size) return;

    uint32_t hash = read_u32_le(data, offset + 1);
    uint8_t str_idx = data[offset + 5];

    const char *field_name = ncs_get_field_name(ctx->ncs, hash);
    if (!field_name) {
        static char hash_buf[32];
        snprintf(hash_buf, sizeof(hash_buf), "0x%08x", hash);
        field_name = hash_buf;
    }

    const char *raw_value = "";
    if (str_idx < ctx->ncs->strings.count && ctx->ncs->strings.strings[str_idx]) {
        raw_value = ctx->ncs->strings.strings[str_idx];
    }

    char string_type[64] = "";
    char string_value[256] = "";
    parse_string_type(raw_value, string_type, sizeof(string_type),
                      string_value, sizeof(string_value));

    if (string_type[0]) {
        fprintf(ctx->file, "%d\t%d\t%zu\t%s\t0x%08x\t%s\t%s\t%s\n",
                ctx->object_id, ctx->depth, offset, "TAG_A",
                hash, field_name, string_type, string_value);
    } else {
        fprintf(ctx->file, "%d\t%d\t%zu\t%s\t0x%08x\t%s\tstring\t%s\n",
                ctx->object_id, ctx->depth, offset, "TAG_A",
                hash, field_name, raw_value);
    }
}

static void tsv_write_tag_b(tsv_context_t *ctx, size_t offset) {
    const uint8_t *data = ctx->ncs->data;

    if (offset + 5 > ctx->ncs->size) return;

    uint32_t val = read_u32_le(data, offset + 1);

    const char *value_type = "u32";
    char value_str[64];

    if (val == 0 || val == 1) {
        value_type = "bool";
        snprintf(value_str, sizeof(value_str), "%s", val ? "true" : "false");
    } else {
        snprintf(value_str, sizeof(value_str), "%u", val);
    }

    fprintf(ctx->file, "%d\t%d\t%zu\t%s\t\t\t%s\t%s\n",
            ctx->object_id, ctx->depth, offset, "TAG_B",
            value_type, value_str);
}

static void tsv_write_tag_c(tsv_context_t *ctx, size_t offset) {
    const uint8_t *data = ctx->ncs->data;

    if (offset + 5 > ctx->ncs->size) return;

    uint32_t val = read_u32_le(data, offset + 1);
    float fval;
    memcpy(&fval, &val, 4);

    // Decide if float or u32 based on value
    const char *value_type = "f32";
    char value_str[64];

    if (fval >= -1e6 && fval <= 1e6 && (fval != (int)fval || fval == 0.0)) {
        snprintf(value_str, sizeof(value_str), "%.6f", fval);
    } else {
        value_type = "u32";
        snprintf(value_str, sizeof(value_str), "%u", val);
    }

    fprintf(ctx->file, "%d\t%d\t%zu\t%s\t\t\t%s\t%s\n",
            ctx->object_id, ctx->depth, offset, "TAG_C",
            value_type, value_str);
}

static void tsv_write_tag_i(tsv_context_t *ctx, size_t offset) {
    const uint8_t *data = ctx->ncs->data;

    if (offset + 5 > ctx->ncs->size) return;

    uint32_t idx = read_u32_le(data, offset + 1);

    fprintf(ctx->file, "%d\t%d\t%zu\t%s\t\t\tindex\t%u\n",
            ctx->object_id, ctx->depth, offset, "TAG_I", idx);
}

static bool try_decode_guid(const uint8_t *data, size_t size, char *output, size_t output_size) {
    if (size != 16) return false;

    int32_t a = (int32_t)read_u32_le(data, 0);
    int32_t b = (int32_t)read_u32_le(data, 4);
    int32_t c = (int32_t)read_u32_le(data, 8);
    int32_t d = (int32_t)read_u32_le(data, 12);

    snprintf(output, output_size, "{a:%d,b:%d,c:%d,d:%d}", a, b, c, d);
    return true;
}

static bool try_decode_vector3(const uint8_t *data, size_t size, char *output, size_t output_size) {
    if (size != 12) return false;

    uint32_t xi, yi, zi;
    memcpy(&xi, data + 0, 4);
    memcpy(&yi, data + 4, 4);
    memcpy(&zi, data + 8, 4);

    float x, y, z;
    memcpy(&x, &xi, 4);
    memcpy(&y, &yi, 4);
    memcpy(&z, &zi, 4);

    if (x >= -1e6 && x <= 1e6 && y >= -1e6 && y <= 1e6 && z >= -1e6 && z <= 1e6) {
        snprintf(output, output_size, "{x:%.6f,y:%.6f,z:%.6f}", x, y, z);
        return true;
    }
    return false;
}

static bool try_decode_range(const uint8_t *data, size_t size, char *output, size_t output_size) {
    if (size != 8) return false;

    uint32_t mini, maxi;
    memcpy(&mini, data + 0, 4);
    memcpy(&maxi, data + 4, 4);

    float min_val, max_val;
    memcpy(&min_val, &mini, 4);
    memcpy(&max_val, &maxi, 4);

    if (min_val >= -1e6 && min_val <= 1e6 && max_val >= -1e6 && max_val <= 1e6) {
        snprintf(output, output_size, "{min:%.6f,max:%.6f}", min_val, max_val);
        return true;
    }
    return false;
}

static void tsv_write_tag_x(tsv_context_t *ctx, size_t offset) {
    ncs_tag_x_t tag;
    size_t bytes_read = ncs_parse_tag_x(ctx->ncs, offset, &tag);

    if (bytes_read == 0) return;

    char value_str[512] = "";
    const char *value_type = "unknown";

    switch (tag.type) {
        case TAG_X_EMPTY:
            value_type = "empty";
            break;

        case TAG_X_STRING:
            value_type = "string";
            ncs_decode_tag_x_string(&tag, value_str, sizeof(value_str));
            break;

        case TAG_X_NUMERIC_PARAMS: {
            value_type = "numeric_array";
            double values[16];
            size_t count = ncs_decode_tag_x_numeric_params(&tag, values, 16);

            char *p = value_str;
            size_t remaining = sizeof(value_str);

            for (size_t i = 0; i < count && i < 8 && remaining > 20; i++) {
                int written = snprintf(p, remaining, "%.6f", values[i]);
                p += written;
                remaining -= written;

                if (i < count - 1 && i < 7) {
                    *p++ = ',';
                    remaining--;
                }
            }
            if (count > 8 && remaining > 5) {
                strcpy(p, ",...");
            }
            break;
        }

        case TAG_X_BINARY: {
            if (try_decode_guid(tag.data, tag.size, value_str, sizeof(value_str))) {
                value_type = "guid";
            } else if (try_decode_vector3(tag.data, tag.size, value_str, sizeof(value_str))) {
                value_type = "vector3";
            } else if (try_decode_range(tag.data, tag.size, value_str, sizeof(value_str))) {
                value_type = "range";
            } else {
                value_type = "binary";
                snprintf(value_str, sizeof(value_str), "<%zu bytes>", tag.size);
            }
            break;
        }
    }

    fprintf(ctx->file, "%d\t%d\t%zu\t%s\t\t\t%s\t%s\n",
            ctx->object_id, ctx->depth, offset, "TAG_X",
            value_type, value_str);

    ncs_free_tag_x(&tag);
}

static void tsv_write_container(tsv_context_t *ctx, size_t offset, const char *tag_name) {
    fprintf(ctx->file, "%d\t%d\t%zu\t%s\t\t\tcontainer\t{begin}\n",
            ctx->object_id, ctx->depth, offset, tag_name);
}

static void tsv_write_container_end(tsv_context_t *ctx, size_t offset) {
    fprintf(ctx->file, "%d\t%d\t%zu\t%s\t\t\tcontainer\t{end}\n",
            ctx->object_id, ctx->depth, offset, "TAG_L");
}

void ncs_output_tsv(const ncs_file_t *ncs, const char *output_path) {
    if (!ncs || !output_path) return;

    FILE *f = fopen(output_path, "w");
    if (!f) {
        fprintf(stderr, "Failed to open output file: %s\n", output_path);
        return;
    }

    tsv_context_t ctx = {
        .file = f,
        .depth = 0,
        .object_id = 0,
        .ncs = ncs
    };

    tsv_write_header(f, ncs);

    // Iterate through binary tags
    for (size_t i = 0; i < ncs->binary.tag_count; i++) {
        ncs_tag_t *tag = &ncs->binary.tags[i];
        size_t offset = tag->offset;

        switch (tag->type) {
            case TAG_A:
                tsv_write_tag_a(&ctx, offset);
                break;

            case TAG_B:
                tsv_write_tag_b(&ctx, offset);
                break;

            case TAG_C:
                tsv_write_tag_c(&ctx, offset);
                break;

            case TAG_E:
                tsv_write_container(&ctx, offset, "TAG_E");
                ctx.depth++;
                ctx.object_id++;
                break;

            case TAG_H:
                tsv_write_container(&ctx, offset, "TAG_H");
                ctx.depth++;
                ctx.object_id++;
                break;

            case TAG_J:
                tsv_write_container(&ctx, offset, "TAG_J");
                ctx.depth++;
                ctx.object_id++;
                break;

            case TAG_I:
                tsv_write_tag_i(&ctx, offset);
                break;

            case TAG_L:
                if (ctx.depth > 0) {
                    ctx.depth--;
                }
                tsv_write_container_end(&ctx, offset);
                break;

            case TAG_X:
                tsv_write_tag_x(&ctx, offset);
                break;

            default:
                break;
        }
    }

    fclose(f);
    printf("TSV output written to: %s\n", output_path);
}

void ncs_output_tsv_strings(const ncs_file_t *ncs, const char *output_path) {
    if (!ncs || !output_path) return;

    FILE *f = fopen(output_path, "w");
    if (!f) {
        fprintf(stderr, "Failed to open output file: %s\n", output_path);
        return;
    }

    fprintf(f, "# NCS String Table: %s\n", ncs->header.type_name);
    fprintf(f, "#\n");
    fprintf(f, "index\toffset\tstring\n");

    for (size_t i = 0; i < ncs->strings.count; i++) {
        fprintf(f, "%zu\t0x%zx\t%s\n",
                i, ncs->strings.offsets[i],
                ncs->strings.strings[i] ? ncs->strings.strings[i] : "(empty)");
    }

    fclose(f);
    printf("String table written to: %s\n", output_path);
}
