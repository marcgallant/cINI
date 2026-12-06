#ifndef cINI__h
#define cINI__h

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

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
cINI * cINI_ParseWithOpts(const char *value, const char **return_parse_end);
cINI * cINI_ParseWithLengthOpts(const char *value, size_t buffer_length, const char **return_parse_end);
cINI * cINI_ParseWithLength(const char *value, size_t buffer_length);

char * cINI_Print(const cINI *item);
void cINI_Delete(cINI *item);

cINI *cINI_GetSection(cINI * root, const char * const name);
cINI * cINI_GetSectionCaseSensitive(cINI * root, const char * const name);
bool cINI_HasSection(cINI * root, const char *name);

cINI * cINI_GetEntry(const cINI * const section, const char * const key);
cINI * cINI_GetEntryCaseSensitive(const cINI * const section, const char * const key);
bool cINI_HasEntry(const cINI * const section, const char *key);

const char * cINI_GetErrorPtr(void);

const char * cINI_GetEntryValue(const cINI * const entry);
bool cINI_SetEntryValue(cINI * entry, const char *value);

bool cINI_GetValue(const cINI * const root, const char *name, const char * const key);
bool cINI_SetValue(const cINI * const root, const char *name, const char * const key, const char * value);

bool cINI_IsEntry(const cINI * const item);
bool cINI_IsSection(const cINI * const item);

cINI * cINI_Create(void); /* global section */
cINI * cINI_CreateEntry(void);
cINI * cINI_CreateSection(void);

cINI * cINI_AddSection(cINI *root, const char *name);
cINI * cINI_AddEntryToSection(cINI *section, const char *key, const char *value);

cINI * cINI_DetachEntryViaPointer(cINI *section, cINI * const entry);
cINI * cINI_DetachEntryFromSection(cINI *section, const char *key);
cINI * cINI_DetachEntryFromSectionCaseSensitive(cINI *section, const char *key);

void cINI_DeleteEntryFromSection(cINI *section, const char *key);
void cINI_DeleteEntryFromSectionCaseSensitive(cINI *section, const char *key);

cINI * cINI_DetachSectionViaPointer(cINI *root, cINI * const section);
cINI * cINI_DetachSection(cINI *root, const char *name);
cINI * cINI_DetachSectionCaseSensitive(cINI *root, const char *name);

void cINI_DeleteSection(cINI *root, const char *name);
void cINI_DeleteSectionCaseSensitive(cINI *root, const char *name);

#ifdef __cplusplus
}
#endif

#endif
