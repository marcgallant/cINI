#include "cINI.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include <ctype.h>

typedef struct {
    const unsigned char *ini;
    size_t position;
} error;
static error global_error = { NULL, 0 };

const char * cINI_GetErrorPtr(void)
{
    return (const char*) (global_error.ini + global_error.position);
}

char * cINI_GetStringValue(const cINI * const item)
{
    if (!cINI_IsString(item))
    {
        return NULL;
    }

    return item->value;
}

const char* cINI_Version(void)
{
    static char version[15];
    sprintf(version, "%i.%i.%i", CINI_VERSION_MAJOR, CINI_VERSION_MINOR, CINI_VERSION_PATCH);

    return version;
}

void cINI_Delete(cINI *item)
{
    cINI *next = NULL;
    while (item != NULL)
    {
        next = item->next;
        if (item->child != NULL)
        {
            cINI_Delete(item->child);
        }
        if (item->value != NULL)
        {
            free(item->value);
            item->value = NULL;
        }
        if (item->name != NULL)
        {
            free(item->name);
            item->name = NULL;
        }
        free(item);
        item = next;
    }
}

typedef struct
{
    unsigned char *buffer;
    size_t length;
    size_t offset;
} printbuffer;

static unsigned char* ensure(printbuffer * const p, size_t needed)
{
    unsigned char *newbuffer = NULL;
    size_t newsize = 0;

    if ((p == NULL) || (p->buffer == NULL))
    {
        return NULL;
    }

    if ((p->length > 0) && (p->offset >= p->length))
    {
        /* make sure that offset is valid */
        return NULL;
    }

    if (needed > INT_MAX)
    {
        /* sizes bigger than INT_MAX are currently not supported */
        return NULL;
    }

    needed += p->offset + 1;
    if (needed <= p->length)
    {
        return p->buffer + p->offset;
    }

    /* calculate new buffer size */
    if (needed > (INT_MAX / 2))
    {
        /* overflow of int, use INT_MAX if possible */
        if (needed <= INT_MAX)
        {
            newsize = INT_MAX;
        }
        else
        {
            return NULL;
        }
    }
    else
    {
        newsize = needed * 2;
    }

    newbuffer = realloc(p->buffer, newsize);
    if (newbuffer == NULL)
    {
        free(p->buffer);
        p->length = 0;
        p->buffer = NULL;

        return NULL;
    }

    p->length = newsize;
    p->buffer = newbuffer;

    return newbuffer + p->offset;
}

/* calculate the new length of the string in a printbuffer and update the offset */
static void update_offset(printbuffer * const buffer)
{
    const unsigned char *buffer_pointer = NULL;
    if ((buffer == NULL) || (buffer->buffer == NULL))
    {
        return;
    }
    buffer_pointer = buffer->buffer + buffer->offset;

    buffer->offset += strlen((const char*)buffer_pointer);
}

/* Render the cstring provided to an escaped version that can be printed. */
static bool print_string_ptr(const unsigned char * const input, printbuffer * const output_buffer)
{
    const unsigned char *input_pointer = NULL;
    unsigned char *output = NULL;
    unsigned char *output_pointer = NULL;
    size_t output_length = 0;
    /* numbers of additional characters needed for escaping */
    size_t escape_characters = 0;

    if (output_buffer == NULL)
    {
        return false;
    }

    /* empty string */
    if (input == NULL)
    {
        output = ensure(output_buffer, sizeof("\"\""));
        if (output == NULL)
        {
            return false;
        }
        strcpy((char*)output, "\"\"");

        return true;
    }

    /* set "flag" to 1 if something needs to be escaped */
    for (input_pointer = input; *input_pointer; input_pointer++)
    {
        switch (*input_pointer)
        {
            case '\"':
            case '\\':
            case '\b':
            case '\f':
            case '\n':
            case '\r':
            case '\t':
                /* one character escape sequence */
                escape_characters++;
                break;
            default:
                if (*input_pointer < 32)
                {
                    /* UTF-16 escape sequence uXXXX */
                    escape_characters += 5;
                }
                break;
        }
    }
    output_length = (size_t)(input_pointer - input) + escape_characters;

    output = ensure(output_buffer, output_length + sizeof("\"\""));
    if (output == NULL)
    {
        return false;
    }

    /* no characters have to be escaped */
    if (escape_characters == 0)
    {
        output[0] = '\"';
        memcpy(output + 1, input, output_length);
        output[output_length + 1] = '\"';
        output[output_length + 2] = '\0';

        return true;
    }

    output[0] = '\"';
    output_pointer = output + 1;
    /* copy the string */
    for (input_pointer = input; *input_pointer != '\0'; (void)input_pointer++, output_pointer++)
    {
        if ((*input_pointer > 31) && (*input_pointer != '\"') && (*input_pointer != '\\'))
        {
            /* normal character, copy */
            *output_pointer = *input_pointer;
        }
        else
        {
            /* character needs to be escaped */
            *output_pointer++ = '\\';
            switch (*input_pointer)
            {
                case '\\':
                    *output_pointer = '\\';
                    break;
                case '\"':
                    *output_pointer = '\"';
                    break;
                case '\b':
                    *output_pointer = 'b';
                    break;
                case '\f':
                    *output_pointer = 'f';
                    break;
                case '\n':
                    *output_pointer = 'n';
                    break;
                case '\r':
                    *output_pointer = 'r';
                    break;
                case '\t':
                    *output_pointer = 't';
                    break;
                default:
                    /* escape and print as unicode codepoint */
                    sprintf((char*)output_pointer, "u%04x", *input_pointer);
                    output_pointer += 4;
                    break;
            }
        }
    }
    output[output_length + 1] = '\"';
    output[output_length + 2] = '\0';

    return true;
}

/* Invoke print_string_ptr (which is useful) on an item. */
static bool print_string(const cINI * const item, printbuffer * const output_buffer)
{
    unsigned char *output_pointer = NULL;

    if (output_buffer == NULL || !cINI_IsString(item))
    {
        return false;
    }

    if (!print_string_ptr((unsigned char *)item->name, output_buffer))
    {
        return false;
    }

    output_pointer = ensure(output_buffer, 1);
    if (output_pointer == NULL)
    {
        return false;
    }

    *output_pointer = '=';
    output_buffer->offset++;

    return print_string_ptr((unsigned char*)item->value, output_buffer);
}

static bool print_section(const cINI * const item, printbuffer * const output_buffer);

static unsigned char *print(const cINI * const item)
{
    static const size_t default_buffer_size = 256;
    printbuffer buffer[1];
    unsigned char *printed = NULL;

    memset(buffer, 0, sizeof(buffer));

    /* create buffer */
    buffer->buffer = (unsigned char*) malloc(default_buffer_size);
    buffer->length = default_buffer_size;
    if (buffer->buffer == NULL)
    {
        goto fail;
    }

    /* print the value */
    if (!print_section(item, buffer))
    {
        goto fail;
    }
    update_offset(buffer);

    printed = (unsigned char*) realloc(buffer->buffer, buffer->offset + 1);
    if (printed == NULL) {
        goto fail;
    }
    buffer->buffer = NULL;

    return printed;

fail:
    if (buffer->buffer != NULL)
    {
        free(buffer->buffer);
        buffer->buffer = NULL;
    }

    if (printed != NULL)
    {
        free(printed);
        printed = NULL;
    }

    return NULL;
}

/* Render a cINI item/entity/structure to text. */
char * cINI_Print(const cINI *item)
{
    return (char*)print(item);
}

static bool print_section(const cINI * const item, printbuffer * const output_buffer)
{
    unsigned char *output_pointer = NULL;

    const cINI *current_section = item;

    if (output_buffer == NULL || !cINI_IsSection(item))
    {
        return false;
    }

    while (current_section) {

        cINI *current_element = item->child;
        /* Compose the output array. */
        /* opening square bracket */
        output_pointer = ensure(output_buffer, 1);
        if (output_pointer == NULL)
        {
            return false;
        }

        *output_pointer = '[';
        output_buffer->offset++;

        if (!print_string_ptr((unsigned char*)current_section->name, output_buffer))
        {
            return false;
        }

        output_pointer = ensure(output_buffer, 2);
        if (output_pointer == NULL)
        {
            return false;
        }
        *output_pointer++ = ']';
        *output_pointer++ = '\0';
        //FIXME offset ?
        output_buffer->offset += 2;

        while (current_element != NULL)
        {
            if (!print_string(current_element, output_buffer))
            {
                return false;
            }
            update_offset(output_buffer);
            if (current_element->next)
            {
                output_pointer = ensure(output_buffer, 2);
                if (output_pointer == NULL)
                {
                    return false;
                }
                *output_pointer++ = ',';
                *output_pointer = '\0';
                output_buffer->offset += 2;
            }
            current_element = current_element->next;
        }

        current_section = current_section->next;
    }

    output_pointer = ensure(output_buffer, 1);
    if (output_pointer == NULL)
    {
        return false;
    }
    *output_pointer = '\0';

    return true;
}

bool cINI_IsString(const cINI * const item)
{
    if (item == NULL)
    {
        return false;
    }

    return (item->type & 0xFF) == cINI_String;
}

bool cINI_IsSection(const cINI * const item)
{
    if (item == NULL)
    {
        return false;
    }

    return (item->type & 0xFF) == cINI_Section;
}
