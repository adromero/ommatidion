#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "ancs_types.h"

#define NS_MAX 20
#define NS_DEDUP_TTL_S 300

typedef struct {
    ancs_notif_t n;
    uint32_t hash;
    int64_t  rx_us;
    bool     uid_valid;
} notif_entry_t;

notif_entry_t *ns_add(ancs_notif_t *n, bool *alert);
bool           ns_remove_uid(uint32_t uid);
void           ns_remove_entry(const notif_entry_t *e);
notif_entry_t *ns_find_uid(uint32_t uid);
notif_entry_t *ns_find_hash(uint32_t hash);
void           ns_invalidate_uids(void);
void           ns_clear(void);
int            ns_count(void);
notif_entry_t *ns_get(int idx);

void text_sanitize(char *s);
bool text_cp_emoji(uint32_t cp);
