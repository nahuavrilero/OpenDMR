#ifndef DM32_YSF_ALIASES_H
#define DM32_YSF_ALIASES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define YSF_DGID_UNKNOWN 0xFF
#define YSF_DGID_LABEL_SIZE 40

void ysf_aliases_init(void);
int ysf_alias_count(void);
bool ysf_alias_at(int index, uint8_t *dgid, char *name, size_t size);
void ysf_dgid_label(char *out, size_t size, const char *direction, uint8_t dgid);

#endif
