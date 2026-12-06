#ifndef cINI__h
#define cINI__h

#ifdef __cplusplus
extern "C"
{
#endif

#include <stddef.h>
#include <stdbool.h>

/* cINI Types: */
#define cINI_Entry   (0)
#define cINI_Section (1 << 0)

/* project version */
#define CINI_VERSION_MAJOR 1
#define CINI_VERSION_MINOR 0
#define CINI_VERSION_PATCH 0

/* The cINI structure: */
typedef struct cINI {
    struct cINI *next;
    struct cINI *prev;
    struct cINI *child;
    int type;
    char *value;
    char *name;
} cINI;

const char* cINI_Version(void);

cINI * cINI_Parse(const char *value);
cINI * cINI_ParseWithLength(const char *value, size_t buffer_length);
cINI * cINI_ParseWithOpts(const char *value, const char **return_parse_end);
cINI * cINI_ParseWithLengthOpts(const char *value, size_t buffer_length, const char **return_parse_end);

char * cINI_Print(const cINI *item);
void cINI_Delete(cINI *item);

const char * cINI_GetErrorPtr(void);

bool cINI_IsEntry(const cINI * const item);
bool cINI_IsSection(const cINI * const item);

#ifdef __cplusplus
}
#endif

#endif
