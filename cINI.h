#ifndef cINI__h
#define cINI__h

#ifdef __cplusplus
extern "C"
{
#endif

#include <stddef.h>
#include <stdbool.h>

/* cINI Types: */
#define cINI_Invalid (0)
#define cINI_String  (1 << 0)
#define cINI_Section (1 << 1)

/* project version */
#define CINI_VERSION_MAJOR 1
#define CINI_VERSION_MINOR 0
#define CINI_VERSION_PATCH 0

typedef struct cINI {
    struct cINI *next;          // Next sibling
    struct cINI *prev;          // Previous sibling

    struct cINI *child;         // First child

    int type;                   // Value type

    char *value;                // Value (NULL for sections)

    char *name;                 // Section name or key name
} cINI;

const char* cINI_Version(void);

cINI * cINI_Parse(const char *value);
cINI * cINI_ParseWithLength(const char *value, size_t buffer_length);
cINI * cINI_ParseWithOpts(const char *value, const char **return_parse_end, bool require_null_terminated);
cINI * cINI_ParseWithLengthOpts(const char *value, size_t buffer_length, const char **return_parse_end, bool require_null_terminated);

char * cINI_Print(const cINI *item);
void cINI_Delete(cINI *item);

const char * cINI_GetErrorPtr(void);

bool cINI_IsString(const cINI * const item);
bool cINI_IsSection(const cINI * const item);

#ifdef __cplusplus
}
#endif

#endif
