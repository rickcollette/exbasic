/*
 * Mini65 - Small 6502 simulator with Atari 8bit bios.
 * Copyright (C) 2017-2019 Daniel Serpell
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>
 */

#include "dosfname.h"
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

// Transforms a string to lowercase, not using locales
static void str_lcase(char *str)
{
    for (; *str; str++)
        if (*str >= 'A' && *str <= 'Z')
            *str = *str + ('a' - 'A');
}

static int get_case(const char *str)
{
    for (; *str; str++)
        if (*str >= 'a' && *str <= 'z')
            return 0;
    return 1;
}

// Converts to the 11 characters of a DOS 2 name, "*" fills with "?".
// Returns 0 if the name is not valid.
static int dos_name(const char *name, char *out)
{
    int pos = 0, end = 8;
    memset(out, ' ', 11);
    for (; *name; name++)
    {
        char c = *name;
        if (c >= 'a' && c <= 'z')
            c = c - 'a' + 'A';
        if (c == '.' && end == 8)
        {
            pos = 8;
            end = 11;
        }
        else if (c == '*')
            while (pos < end)
                out[pos++] = '?';
        else if (pos < end && (c == '?' || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')))
            out[pos++] = c;
        else
            return 0;
    }
    return out[0] != ' ';
}

static int cmp_entry(const void *a, const void *b)
{
    return strcmp(a, b);
}

FILE *dosfdir(const char *root, const char *pattern)
{
    char pat[12] = "???????????", name[12] = "", line[64][20];
    int num = 0;
    if (*pattern && !dos_name(pattern, pat))
        return 0;
    DIR *dir = opendir(root);
    if (!dir)
        return 0;
    // The directory of DOS 2 has up to 64 files
    for (struct dirent *e; num < 64 && (e = readdir(dir));)
    {
        char fullname[strlen(root) + strlen(e->d_name) + 2];
        struct stat st;
        int i = 0;
        sprintf(fullname, "%s/%s", root, e->d_name);
        if (!dos_name(e->d_name, name) || stat(fullname, &st) || !S_ISREG(st.st_mode))
            continue;
        while (i < 11 && (pat[i] == '?' || pat[i] == name[i]))
            i++;
        if (i == 11)
        {
            // Each sector has 125 bytes of the file
            long sectors = (st.st_size + 124) / 125;
            sprintf(line[num++], "  %s %03d", name, sectors > 999 ? 999 : (int)sectors);
        }
    }
    closedir(dir);
    // The order does not depend on the host
    qsort(line, num, sizeof(line[0]), cmp_entry);
    FILE *f = tmpfile();
    if (!f)
        return 0;
    for (int i = 0; i < num; i++)
        fprintf(f, "%s\x9b", line[i]);
    fprintf(f, "707 FREE SECTORS\x9b");
    rewind(f);
    return f;
}

FILE *dosfopen(const char *root, const char *name, const char *mode)
{
    // Build the full name: root + '/' + name + NUL
    char fullname[strlen(root) + strlen(name) + 2];

    // Easy, check if file already exists
    struct stat st;
    sprintf(fullname, "%s/%s", root, name);
    if (0 == stat(fullname, &st))
        return fopen(fullname, mode);

    // Not, check if file with lower case exists:
    str_lcase(fullname + strlen(root));
    if (0 == stat(fullname, &st))
        return fopen(fullname, mode);
    // No, check if there are lower-case letters in the file name
    else if (get_case(name))
    {
        // Yes, use filename as is
        sprintf(fullname, "%s/%s", root, name);
        return fopen(fullname, mode);
    }
    else
        // No, convert to lowercase
        return fopen(fullname, mode);
}
