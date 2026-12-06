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

const char* cINI_Version(void)
{
    static char version[15];
    sprintf(version, "%i.%i.%i", CINI_VERSION_MAJOR, CINI_VERSION_MINOR, CINI_VERSION_PATCH);

    return version;
}

/* Case insensitive string comparison, doesn't consider two NULL pointers equal though */
static int case_insensitive_strcmp(const unsigned char *string1, const unsigned char *string2)
{
    if ((string1 == NULL) || (string2 == NULL))
    {
        return 1;
    }

    if (string1 == string2)
    {
        return 0;
    }

    for(; tolower(*string1) == tolower(*string2); (void)string1++, string2++)
    {
        if (*string1 == '\0')
        {
            return 0;
        }
    }

    return tolower(*string1) - tolower(*string2);
}

static cINI *cINI_New_Item(void)
{
    cINI* node = (cINI *)calloc(1, sizeof(cINI));
    return node;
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

typedef struct
{
    const unsigned char *content;
    size_t length;
    size_t offset;
} parse_buffer;

/* check if the given size is left to read in a given parse buffer (starting with 1) */
#define can_read(buffer, size) ((buffer != NULL) && (((buffer)->offset + size) <= (buffer)->length))
/* check if the buffer can be accessed at the given index (starting with 0) */
#define can_access_at_index(buffer, index) ((buffer != NULL) && (((buffer)->offset + index) < (buffer)->length))
#define cannot_access_at_index(buffer, index) (!can_access_at_index(buffer, index))
/* get a pointer to the buffer at the position */
#define buffer_at_offset(buffer) ((buffer)->content + (buffer)->offset)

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

    newbuffer = (unsigned char*)realloc(p->buffer, newsize);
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
static bool print_string(const unsigned char * const input, printbuffer * const output_buffer)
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
        output = ensure(output_buffer, sizeof(""));
        if (output == NULL)
        {
            return false;
        }
        strcpy((char*)output, "");

        return true;
    }

    /* set "flag" to 1 if something needs to be escaped */
    for (input_pointer = input; *input_pointer; input_pointer++)
    {
        switch (*input_pointer)
        {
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

    output = ensure(output_buffer, output_length + sizeof(""));
    if (output == NULL)
    {
        return false;
    }

    /* no characters have to be escaped */
    if (escape_characters == 0)
    {
        memcpy(output, input, output_length);
        output[output_length + 1] = '\0';

        return true;
    }

    output_pointer = output;
    /* copy the string */
    for (input_pointer = input; *input_pointer != '\0'; (void)input_pointer++, output_pointer++)
    {
        if ((*input_pointer > 31) && (*input_pointer != '\\'))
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
    output[output_length + 1] = '\0';

    return true;
}

/* parse 4 digit hexadecimal number */
static unsigned parse_hex4(const unsigned char * const input)
{
    unsigned int h = 0;
    size_t i = 0;

    for (i = 0; i < 4; i++)
    {
        /* parse digit */
        if ((input[i] >= '0') && (input[i] <= '9'))
        {
            h += (unsigned int) input[i] - '0';
        }
        else if ((input[i] >= 'A') && (input[i] <= 'F'))
        {
            h += (unsigned int) 10 + input[i] - 'A';
        }
        else if ((input[i] >= 'a') && (input[i] <= 'f'))
        {
            h += (unsigned int) 10 + input[i] - 'a';
        }
        else /* invalid */
        {
            return 0;
        }

        if (i < 3)
        {
            /* shift left to make place for the next nibble */
            h = h << 4;
        }
    }

    return h;
}

/* converts a UTF-16 literal to UTF-8
 * A literal can be one or two sequences of the form \uXXXX */
static unsigned char utf16_literal_to_utf8(const unsigned char * const input_pointer, const unsigned char * const input_end, unsigned char **output_pointer)
{
    long unsigned int codepoint = 0;
    unsigned int first_code = 0;
    const unsigned char *first_sequence = input_pointer;
    unsigned char utf8_length = 0;
    unsigned char utf8_position = 0;
    unsigned char sequence_length = 0;
    unsigned char first_byte_mark = 0;

    if ((input_end - first_sequence) < 6)
    {
        /* input ends unexpectedly */
        goto fail;
    }

    /* get the first utf16 sequence */
    first_code = parse_hex4(first_sequence + 2);

    /* check that the code is valid */
    if (((first_code >= 0xDC00) && (first_code <= 0xDFFF)))
    {
        goto fail;
    }

    /* UTF16 surrogate pair */
    if ((first_code >= 0xD800) && (first_code <= 0xDBFF))
    {
        const unsigned char *second_sequence = first_sequence + 6;
        unsigned int second_code = 0;
        sequence_length = 12; /* \uXXXX\uXXXX */

        if ((input_end - second_sequence) < 6)
        {
            /* input ends unexpectedly */
            goto fail;
        }

        if ((second_sequence[0] != '\\') || (second_sequence[1] != 'u'))
        {
            /* missing second half of the surrogate pair */
            goto fail;
        }

        /* get the second utf16 sequence */
        second_code = parse_hex4(second_sequence + 2);
        /* check that the code is valid */
        if ((second_code < 0xDC00) || (second_code > 0xDFFF))
        {
            /* invalid second half of the surrogate pair */
            goto fail;
        }


        /* calculate the unicode codepoint from the surrogate pair */
        codepoint = 0x10000 + (((first_code & 0x3FF) << 10) | (second_code & 0x3FF));
    }
    else
    {
        sequence_length = 6; /* \uXXXX */
        codepoint = first_code;
    }

    /* encode as UTF-8
     * takes at maximum 4 bytes to encode:
     * 11110xxx 10xxxxxx 10xxxxxx 10xxxxxx */
    if (codepoint < 0x80)
    {
        /* normal ascii, encoding 0xxxxxxx */
        utf8_length = 1;
    }
    else if (codepoint < 0x800)
    {
        /* two bytes, encoding 110xxxxx 10xxxxxx */
        utf8_length = 2;
        first_byte_mark = 0xC0; /* 11000000 */
    }
    else if (codepoint < 0x10000)
    {
        /* three bytes, encoding 1110xxxx 10xxxxxx 10xxxxxx */
        utf8_length = 3;
        first_byte_mark = 0xE0; /* 11100000 */
    }
    else if (codepoint <= 0x10FFFF)
    {
        /* four bytes, encoding 1110xxxx 10xxxxxx 10xxxxxx 10xxxxxx */
        utf8_length = 4;
        first_byte_mark = 0xF0; /* 11110000 */
    }
    else
    {
        /* invalid unicode codepoint */
        goto fail;
    }

    /* encode as utf8 */
    for (utf8_position = (unsigned char)(utf8_length - 1); utf8_position > 0; utf8_position--)
    {
        /* 10xxxxxx */
        (*output_pointer)[utf8_position] = (unsigned char)((codepoint | 0x80) & 0xBF);
        codepoint >>= 6;
    }
    /* encode first byte */
    if (utf8_length > 1)
    {
        (*output_pointer)[0] = (unsigned char)((codepoint | first_byte_mark) & 0xFF);
    }
    else
    {
        (*output_pointer)[0] = (unsigned char)(codepoint & 0x7F);
    }

    *output_pointer += utf8_length;

    return sequence_length;

fail:
    return 0;
}

static bool is_delimiter(const unsigned char c, const unsigned char delimiter[])
{
    size_t i = 0;
    while (delimiter[i] != '\0') {
        if (c == delimiter[i])
        {
            return true;
        }
        i++;
    }

    return false;
}

static bool is_ws(const unsigned char c)
{
    return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\f') || (c == '\v');
}

static void skip_ws(parse_buffer * const buffer)
{
    while (can_access_at_index(buffer, 0) && is_ws(buffer_at_offset(buffer)[0]))
    {
        buffer->offset++;
    }
}

static char *dup_trimmed(const unsigned char *start, const unsigned char *end)
{
    size_t length;
    char *out;

    while ((start < end) && is_ws(*start))
    {
        start++;
    }

    while ((end > start) && is_ws(end[-1]))
    {
        end--;
    }

    length = (size_t)(end - start);
    out = (char *)malloc(length + 1);
    if (out != NULL)
    {
        memcpy(out, start, length);
        out[length] = '\0';
    }
    return out;
}

static bool parse_string(char **ret, parse_buffer * const input_buffer, const unsigned char delimiter[])
{
    const unsigned char *input_pointer = buffer_at_offset(input_buffer);
    const unsigned char *input_end = buffer_at_offset(input_buffer);
    unsigned char *output_pointer = NULL;
    unsigned char *output = NULL;

    {
        /* calculate approximate size of the output (overestimate) */
        size_t allocation_length = 0;
        size_t skipped_bytes = 0;
        while (((size_t)(input_end - input_buffer->content) < input_buffer->length)
            && !is_delimiter(*input_end, delimiter))
        {
            /* is escape sequence */
            if (input_end[0] == '\\')
            {
                if ((size_t)(input_end + 1 - input_buffer->content) >= input_buffer->length)
                {
                    /* prevent buffer overflow when last input character is a backslash */
                    goto fail;
                }
                skipped_bytes++;
                input_end++;
            }
            input_end++;
        }
        if (((size_t)(input_end - input_buffer->content) >= input_buffer->length)
            || !is_delimiter(*input_end, delimiter))
        {
            goto fail; /* string ended unexpectedly */
        }

        /* This is at most how much we need for the output */
        allocation_length = (size_t) (input_end - buffer_at_offset(input_buffer)) - skipped_bytes;
        output = (unsigned char *)malloc(allocation_length + sizeof(""));
        if (output == NULL)
        {
            goto fail; /* allocation failure */
        }
    }

    output_pointer = output;
    /* loop through the string literal */
    while (input_pointer < input_end)
    {
        if (*input_pointer != '\\')
        {
            *output_pointer++ = *input_pointer++;
        }
        /* escape sequence */
        else
        {
            unsigned char sequence_length = 2;
            if ((input_end - input_pointer) < 1)
            {
                goto fail;
            }

            switch (input_pointer[1])
            {
                case 'b':
                    *output_pointer++ = '\b';
                    break;
                case 'f':
                    *output_pointer++ = '\f';
                    break;
                case 'n':
                    *output_pointer++ = '\n';
                    break;
                case 'r':
                    *output_pointer++ = '\r';
                    break;
                case 't':
                    *output_pointer++ = '\t';
                    break;
                case '\"':
                case '\\':
                case '/':
                    *output_pointer++ = input_pointer[1];
                    break;

                /* UTF-16 literal */
                case 'u':
                    sequence_length = utf16_literal_to_utf8(input_pointer, input_end, &output_pointer);
                    if (sequence_length == 0)
                    {
                        /* failed to convert UTF16-literal to UTF-8 */
                        goto fail;
                    }
                    break;

                default:
                    goto fail;
            }
            input_pointer += sequence_length;
        }
    }

    /* zero terminate the output */
    *output_pointer = '\0';

    *ret = dup_trimmed(output, output_pointer);
    free(output);

    input_buffer->offset = (size_t) (input_end - input_buffer->content);

    return true;

fail:
    if (output != NULL)
    {
        free(output);
        output = NULL;
    }

    if (input_pointer != NULL)
    {
        input_buffer->offset = (size_t)(input_pointer - input_buffer->content);
    }

    return false;
}

static bool print_entry(const cINI * const item, printbuffer * const output_buffer)
{
    unsigned char *output_pointer = NULL;

    if (output_buffer == NULL || !cINI_IsEntry(item))
    {
        return false;
    }

    if (!print_string((unsigned char *)item->name, output_buffer))
    {
        return false;
    }
    update_offset(output_buffer);

    if (item->value) {
        output_pointer = ensure(output_buffer, 1);
        if (output_pointer == NULL)
        {
            return false;
        }

        *output_pointer++ = '=';
        output_buffer->offset++;

        if (!print_string((unsigned char*)item->value, output_buffer))
        {
            return false;
        }
        update_offset(output_buffer);
    }

    output_pointer = ensure(output_buffer, 1);
    if (output_pointer == NULL)
    {
        return false;
    }

    *output_pointer++ = '\n';
    output_buffer->offset++;

    return true;
}

static bool parse_entry(cINI * const item, parse_buffer * const buffer)
{
    const unsigned char delimiter_key[] = { '=', ':', '\n', '\0' };
    const unsigned char delimiter_value[] = { '\n', '\0' };

    if (!parse_string(&item->name, buffer, delimiter_key))
    {
        return false;
    }

    if (buffer_at_offset(buffer)[0] == '='
        || buffer_at_offset(buffer)[0] == ':')
    {
        buffer->offset++;
        if (!parse_string(&item->value, buffer, delimiter_value))
        {
            return false;
        }
    }

    item->type = cINI_Entry;

    return true;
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

        cINI *current_entry = current_section->child;

        /* Compose the output array. */
        /* opening square bracket */
        if (current_section->name)
        {
            output_pointer = ensure(output_buffer, 1);
            if (output_pointer == NULL)
            {
                return false;
            }
            *output_pointer = '[';
            output_buffer->offset++;

            if (!print_string((unsigned char*)current_section->name, output_buffer))
            {
                return false;
            }
            update_offset(output_buffer);

            output_pointer = ensure(output_buffer, 2);
            if (output_pointer == NULL)
            {
                return false;
            }
            *output_pointer++ = ']';
            *output_pointer++ = '\n';
            output_buffer->offset += 2;
        }

        while (current_entry != NULL)
        {
            if (!print_entry(current_entry, output_buffer))
            {
                return false;
            }
            update_offset(output_buffer);

            current_entry = current_entry->next;
        }

        current_section = current_section->next;
    }

    return true;
}

static bool parse_body(cINI * const item, parse_buffer * const buffer)
{
    cINI *head = NULL; /* head of the linked list */
    cINI *current_item = NULL;

    skip_ws(buffer);
    while (can_access_at_index(buffer, 0)
        && buffer_at_offset(buffer)[0] != '['
        && buffer_at_offset(buffer)[0] != '\0')
    {
        if (can_access_at_index(buffer, 0)
            && buffer_at_offset(buffer)[0] == '\n')
        {
            buffer->offset++;
        }
        else if (can_access_at_index(buffer, 0)
            && (buffer_at_offset(buffer)[0] == ';'
            || buffer_at_offset(buffer)[0] == '#'))
        {
            buffer->offset++;

            while (can_access_at_index(buffer, 0)
                && buffer_at_offset(buffer)[0] != '\n')
            {
                buffer->offset++;
            }
            buffer->offset++;
        }
        else
        {
            cINI *new_item = cINI_New_Item();
            if (new_item == NULL)
            {
                goto fail; /* allocation failure */
            }

            /* attach next item to list */
            if (head == NULL)
            {
                /* start the linked list */
                current_item = head = new_item;
            }
            else
            {
                /* add to the end and advance */
                current_item->next = new_item;
                new_item->prev = current_item;
                current_item = new_item;
            }

            if (!parse_entry(current_item, buffer))
            {
                goto fail;
            }

            if (can_access_at_index(buffer, 0)
                && buffer_at_offset(buffer)[0] != '\n')
            {
                goto fail;
            }

            buffer->offset++;
        }
        skip_ws(buffer);
    }

    item->type = cINI_Section;
    item->child = head;

    return true;

fail:
    if (head != NULL)
    {
        cINI_Delete(head);
    }

    return false;
}

static bool parse_section(cINI * const item, parse_buffer * const buffer)
{
    const unsigned char delimiter[] = { ']', '\n', '\0' };

    if (can_access_at_index(buffer, 0)
        && buffer_at_offset(buffer)[0] != '[')
    {
        return false;
    }
    buffer->offset++;

    if (!parse_string(&item->name, buffer, delimiter))
    {
        return false;
    }

    if (can_access_at_index(buffer, 0)
        && buffer_at_offset(buffer)[0] != ']')
    {
        return false;
    }
    buffer->offset++;

    while (can_access_at_index(buffer, 0)
        && buffer_at_offset(buffer)[0] != '\n')
    {
        buffer->offset++;
    }

    if (can_access_at_index(buffer, 0)
        && buffer_at_offset(buffer)[0] != '\n')
    {
        return false;
    }

    buffer->offset++;

    if (!parse_body(item, buffer))
    {
        return false;
    }

    return true;
}

static unsigned char *print_ini(const cINI * const item)
{
    static const size_t default_buffer_size = 256;
    printbuffer buffer[1];
    unsigned char *printed = NULL;

    memset(buffer, 0, sizeof(buffer));

    /* create buffer */
    buffer->buffer = (unsigned char *)malloc(default_buffer_size);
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

/* skip the UTF-8 BOM (byte order mark) if it is at the beginning of a buffer */
static void skip_utf8_bom(parse_buffer * const buffer)
{
    if (can_access_at_index(buffer, 4)
        && (strncmp((const char*)buffer_at_offset(buffer), "\xEF\xBB\xBF", 3) == 0))
    {
        buffer->offset += 3;
    }
}

static bool parse_ini(cINI * const item, parse_buffer * const buffer)
{
    cINI *current_item = NULL;

    skip_utf8_bom(buffer);

    /* start the linked list */
    current_item = item;

    if (!parse_body(current_item, buffer))
    {
        return false;
    }

    while (can_access_at_index(buffer, 0) && buffer_at_offset(buffer)[0] != '\0')
    {
        cINI *new_item = cINI_New_Item();
        if (new_item == NULL)
        {
            return false; /* allocation failure */
        }

        /* add to the end and advance */
        current_item->next = new_item;
        new_item->prev = current_item;
        current_item = new_item;

        if (!parse_section(current_item, buffer))
        {
            return false;
        }
    }

    return true;
}

/* Render a cINI item/entity/structure to text. */
char * cINI_Print(const cINI *item)
{
    return (char*)print_ini(item);
}

cINI * cINI_ParseWithOpts(const char *value, const char **return_parse_end)
{
    size_t buffer_length;

    if (NULL == value)
    {
        return NULL;
    }

    /* Adding null character size due to require_null_terminated. */
    buffer_length = strlen(value) + sizeof("");

    return cINI_ParseWithLengthOpts(value, buffer_length, return_parse_end);
}

/* Parse an object - create a new root, and populate. */
cINI * cINI_ParseWithLengthOpts(const char *value, size_t buffer_length, const char **return_parse_end)
{
    parse_buffer buffer = { 0, 0, 0 };
    cINI *item = NULL;

    /* reset error position */
    global_error.ini = NULL;
    global_error.position = 0;

    if (value == NULL || 0 == buffer_length)
    {
        goto fail;
    }

    item = cINI_New_Item();
    if (item == NULL)
    {
        goto fail; /* allocation failure */
    }

    buffer.content = (const unsigned char*)value;
    buffer.length = buffer_length;
    buffer.offset = 0;

    if (!parse_ini(item, &buffer))
    {
        /* parse failure. ep is set. */
        goto fail;
    }

    if ((buffer.offset >= buffer.length) || buffer_at_offset(&buffer)[0] != '\0')
    {
        goto fail;
    }

    if (return_parse_end)
    {
        *return_parse_end = (const char*)buffer_at_offset(&buffer);
    }

    return item;

fail:
    if (item != NULL)
    {
        cINI_Delete(item);
    }

    if (value != NULL)
    {
        error local_error;
        local_error.ini = (const unsigned char*)value;
        local_error.position = 0;

        if (buffer.offset < buffer.length)
        {
            local_error.position = buffer.offset;
        }
        else if (buffer.length > 0)
        {
            local_error.position = buffer.length - 1;
        }

        if (return_parse_end != NULL)
        {
            *return_parse_end = (const char*)local_error.ini + local_error.position;
        }

        global_error = local_error;
    }

    return NULL;
}

/* Default options for cINI_Parse */
cINI * cINI_Parse(const char *value)
{
    return cINI_ParseWithOpts(value, 0);
}

cINI * cINI_ParseWithLength(const char *value, size_t buffer_length)
{
    return cINI_ParseWithLengthOpts(value, buffer_length, 0);
}

static cINI *get_section(cINI * root, const char * const name, const bool case_sensitive)
{
    cINI *current_section = root;

    if (!cINI_IsSection(current_section))
    {
        return NULL;
    }

    if (name == NULL)
    {
        return current_section;
    }

    current_section = root->next;
    if (case_sensitive)
    {
        while (current_section != NULL && strcmp(name, current_section->name) != 0)
        {
            current_section = current_section->next;
        }
    }
    else
    {
        while ((current_section != NULL) && (case_insensitive_strcmp((const unsigned char*)name, (const unsigned char*)(current_section->name)) != 0))
        {
            current_section = current_section->next;
        }
    }

    return current_section;
}

cINI *cINI_GetSection(cINI * root, const char * const name)
{
    return get_section(root, name, false);
}

cINI * cINI_GetSectionCaseSensitive(cINI * root, const char * const name)
{
    return get_section(root, name, true);
}

bool cINI_HasSection(cINI * root, const char *name)
{
    return cINI_GetSection(root, name) ? 1 : 0;
}

static cINI *get_entry(const cINI * const section, const char * const key, const bool case_sensitive)
{
    cINI *current_entry = NULL;

    if (!cINI_IsSection(section) || key == NULL)
    {
        return NULL;
    }

    current_entry = section->child;
    if (case_sensitive)
    {
        while (current_entry != NULL && current_entry->name != NULL && strcmp(key, current_entry->name) != 0)
        {
            current_entry = current_entry->next;
        }
    }
    else
    {
        while ((current_entry != NULL) && (case_insensitive_strcmp((const unsigned char*)key, (const unsigned char*)(current_entry->name)) != 0))
        {
            current_entry = current_entry->next;
        }
    }

    if (current_entry == NULL || current_entry->name == NULL)
    {
        return NULL;
    }

    return current_entry;
}

cINI * cINI_GetEntry(const cINI * const section, const char * const key)
{
    return get_entry(section, key, false);
}

cINI * cINI_GetEntryCaseSensitive(const cINI * const section, const char * const key)
{
    return get_entry(section, key, true);
}

bool cINI_HasEntry(const cINI * const section, const char *key)
{
    return cINI_GetEntry(section, key) ? 1 : 0;
}

const char * cINI_GetEntryValue(const cINI * const entry)
{
    if (!cINI_IsEntry(entry))
    {
        return NULL;
    }
    return entry->value;
}


static char *cINI_strdup(const char *s)
{
    size_t len = strlen(s) + 1;
    char *copy = (char *)malloc(len);
    if (copy != NULL)
    {
        memcpy(copy, s, len);
    }
    return copy;
}

bool cINI_SetEntryValue(cINI * entry, const char *value)
{
    char *copy = NULL;

    if (!cINI_IsEntry(entry))
    {
        return false;
    }

    copy = cINI_strdup(value);
    if (copy == NULL)
    {
        return false;
    }

    free(entry->value);
    entry->value = copy;

    return true;
}

const char * cINI_GetValue(cINI * root, const char *name, const char * const key)
{
    cINI * section = cINI_GetSection(root, name);
    cINI *entry = NULL;

    if (section == NULL)
    {
        return NULL;
    }

    entry = cINI_GetEntry(section, key);
    if (entry == NULL)
    {
        return NULL;
    }

    return cINI_GetEntryValue(entry);
}

bool cINI_SetValue(cINI * root, const char *name, const char * const key, const char * value)
{
    cINI * section = cINI_GetSection(root, name);
    cINI *entry = NULL;

    if (section == NULL)
    {
        return false;
    }

    entry = cINI_GetEntry(section, key);
    if (entry == NULL)
    {
        return false;
    }

    return cINI_SetEntryValue(entry, value);
}

bool cINI_IsEntry(const cINI * const item)
{
    if (item == NULL)
    {
        return false;
    }

    return (item->type & 0xFF) == cINI_Entry;
}

bool cINI_IsSection(const cINI * const item)
{
    if (item == NULL)
    {
        return false;
    }

    return (item->type & 0xFF) == cINI_Section;
}

static cINI *cINI_NewNode(int type, const char *name, const char *value)
{
    cINI *node = (cINI *)calloc(1, sizeof(cINI));
    if (node == NULL)
    {
        return NULL;
    }

    node->type = type;

    if (name != NULL)
    {
        node->name = cINI_strdup(name);
        if (node->name == NULL)
        {
            free(node);
            return NULL;
        }
    }

    if (value != NULL)
    {
        node->value = cINI_strdup(value);
        if (node->value == NULL)
        {
            free(node->name);
            free(node);
            return NULL;
        }
    }

    return node;
}


cINI * cINI_Create(void)
{
    return cINI_NewNode(cINI_Section, NULL, NULL);
}

cINI * cINI_CreateEntry(const char * const key, const char * const value)
{
    return cINI_NewNode(cINI_Entry, key, value);
}

cINI * cINI_CreateSection(const char * const name)
{
    return cINI_NewNode(cINI_Section, name, NULL);
}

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
