/* MIT License
 *
 * Copyright (c) 2024 Joseph
 * All rights reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 *  The above copyright notice and this permission notice shall be included in all
 *  copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <limits.h>

#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>

#include "file_util.h"

const char *
FFGetSysHomePath(
        void
        )
{
    char *home = NULL;

#ifdef __linux__
    home = getenv("HOME");
#else
    #error "Unsupported platform"
#endif

    return (const char *)home;
}

size_t
FFGetSysDataPathLength(
        void
        )
{
    const char *data = NULL;
    size_t len = 0;

#ifdef __linux__
    data = getenv("XDG_DATA_HOME");

    if(!data || !*data)
    {   
        data = getenv("HOME");

        if(data)
        {   len = strlen(data) + sizeof("/.local/share/") - 1;
        }
    }
    else
    {   
        len = strlen(data);
    }

#endif
    return len;
}

int
FFGetSysDataPath(
        char *buff,
        size_t buff_len,
        size_t *len_return
        )
{
    if(!buff || !buff_len)
    {   return EXIT_FAILURE;
    }

    const char *data = NULL;
#ifdef __linux__
    data = getenv("XDG_DATA_HOME");

    if(data && *data)
    {
        int len = snprintf(buff, buff_len, "%s", data);

        if(len < 0 || (size_t)len >= buff_len)
        {   return EXIT_FAILURE;
        }

        if(len_return)
        {   *len_return = (size_t)len;
        }

        return EXIT_SUCCESS;
    }

    data = getenv("HOME");

    if(data)
    {   
        const int SNPRINTF_FAILURE = -1;
        const char *const LINUX_CONFIG = "/.local/share/";
        int len = snprintf(buff, buff_len, "%s%s", data, LINUX_CONFIG);
    
        if(len == SNPRINTF_FAILURE)
        {   return EXIT_FAILURE;
        }

        if((unsigned int)len >= buff_len)
        {   return EXIT_FAILURE;
        }

        if(len_return)
        {   *len_return = len;
        }
        return EXIT_SUCCESS;
    }
#endif
    return EXIT_FAILURE;
}

size_t
FFGetSysCachePathLength(
        void
        )
{
    const char *cache = NULL;
    size_t len = 0;

#ifdef __linux__
    cache = getenv("XDG_CACHE_HOME");

    if(!cache || !*cache)
    {   
        cache = getenv("HOME");

        if(cache)
        {   len = strlen(cache) + sizeof("/.cache/") - 1;
        }
    }
    else
    {   
        len = strlen(cache);
    }

#endif
    return len;
}

int
FFGetSysCachePath(
        char *buff,
        size_t buff_len,
        size_t *len_return
        )
{
    if(!buff || !buff_len)
    {   return EXIT_FAILURE;
    }

    const char *cache = NULL;
#ifdef __linux__
    cache = getenv("XDG_CACHE_HOME");

    if(cache && *cache)
    {
        int len = snprintf(buff, buff_len, "%s", cache);

        if(len < 0 || (size_t)len >= buff_len)
        {   return EXIT_FAILURE;
        }

        if(len_return)
        {   *len_return = (size_t)len;
        }

        return EXIT_SUCCESS;
    }

    cache = getenv("HOME");

    if(cache)
    {   
        const int SNPRINTF_FAILURE = -1;
        const char *const LINUX_CONFIG = "/.cache/";
        int len = snprintf(buff, buff_len, "%s%s", cache, LINUX_CONFIG);
    
        if(len == SNPRINTF_FAILURE)
        {   return EXIT_FAILURE;
        }

        if((unsigned int)len >= buff_len)
        {   return EXIT_FAILURE;
        }

        if(len_return)
        {   *len_return = len;
        }
        return EXIT_SUCCESS;
    }
#endif
    return EXIT_FAILURE;
}


size_t
FFGetSysConfigPathLength(
        void
        )
{
    const char *home = NULL;
    size_t len = 0;

#ifdef __linux__
    home = getenv("XDG_CONFIG_HOME");

    if(!home || !*home)
    {   
        home = getenv("HOME");

        if(home)
        {   len = strlen(home) + sizeof("/.config/") - 1;
        }
    }
    else
    {   
        len = strlen(home);
    }

#endif
    return len;
}


int
FFGetSysConfigPath(
        char *buff,
        size_t buff_len,
        size_t *len_return
        )
{
    if(!buff || !buff_len)
    {   return EXIT_FAILURE;
    }

    const char *home = NULL;
#ifdef __linux__
    home = getenv("XDG_CONFIG_HOME");

    if(home && *home)
    {
        int len = snprintf(buff, buff_len, "%s", home);

        if(len < 0 || (size_t)len >= buff_len)
        {   return EXIT_FAILURE;
        }

        if(len_return)
        {   *len_return = (size_t)len;
        }

        return EXIT_SUCCESS;
    }

    home = getenv("HOME");

    if(home)
    {   
        const int SNPRINTF_FAILURE = -1;
        const char *const LINUX_CONFIG = "/.config/";
        int len = snprintf(buff, buff_len, "%s%s", home, LINUX_CONFIG);
    
        if(len == SNPRINTF_FAILURE)
        {   return EXIT_FAILURE;
        }

        if((unsigned int)len >= buff_len)
        {   return EXIT_FAILURE;
        }

        if(len_return)
        {   *len_return = len;
        }
        return EXIT_SUCCESS;
    }
#endif
    return EXIT_FAILURE;
}

int
FFDirExists(
        const char *DIR_NAME
        )
{
    if(!DIR_NAME)
    {   return 0;
    }
    const int NOT_FOUND = -1;
    int statstatus = 0; 
    struct stat st = {0};

    statstatus = stat(DIR_NAME, &st);

    const int FOUND = statstatus != NOT_FOUND;
    const int IS_DIRECTORY = S_ISDIR(st.st_mode);

    return FOUND && IS_DIRECTORY;
}

int 
FFCreateDir(
        char *DIR_NAME
        )
{
    if(!DIR_NAME || !*DIR_NAME)
    {   return EXIT_FAILURE;
    }

    char *end;

    for(end = DIR_NAME + 1;; ++end)
    {
        if(*end && *end != '/')
        {   continue;
        }

        char saved = *end;
        *end = '\0';

        int status = mkdir(DIR_NAME, 0777);
        int ok = !status || (errno == EEXIST && FFDirExists(DIR_NAME));

        *end = saved;

        if(!ok)
        {   return EXIT_FAILURE;
        }

        if(!saved)
        {   return EXIT_SUCCESS;
        }
    }
}

int
FFCreatePath(
        char *FULL_PATH
        )
{
    if(!FULL_PATH || !*FULL_PATH)
    {   return EXIT_FAILURE;
    }

    char *slash = strrchr(FULL_PATH, '/');

    if(slash && slash != FULL_PATH)
    {
        int status;

        *slash = '\0';
        status = FFCreateDir(FULL_PATH);
        *slash = '/';

        if(status != EXIT_SUCCESS)
        {   return EXIT_FAILURE;
        }
    }

    if(FFFileExists(FULL_PATH))
    {   return EXIT_SUCCESS;
    }

    FILE *fp = fopen(FULL_PATH, "ab");

    if(!fp)
    {   return EXIT_FAILURE;
    }

    return fclose(fp) == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

int
FFPathExists(
        const char *FULL_PATH
        )
{
    if(!FULL_PATH)
    {   return 0;
    }

    return access(FULL_PATH, F_OK) == 0;
}

int
FFFileExists(
        const char *FILE_NAME
        )
{   
    if(!FILE_NAME)
    {   return 0;
    }

    const int NOT_FOUND = -1;
    int statstatus = 0; 
    struct stat st = {0};

    statstatus = stat(FILE_NAME, &st);

    const int FOUND = statstatus != NOT_FOUND;
    const int IS_FILE = S_ISREG(st.st_mode);

    return FOUND && IS_FILE;
}

int
FFCreateFile(
        char *FILE_NAME
        )
{   return FFCreatePath(FILE_NAME);
}

int
FFIsFileEmpty(
        const char *FILE_NAME
        )
{
    int ret = 0;

    if(FFFileExists(FILE_NAME))
    {
        FILE *fr = fopen(FILE_NAME, "r");
        if(fr)
        {
            int c = fgetc(fr);

            if(c == EOF)
            {   ret = 1;
            }

            fclose(fr);
        }
    }

    return ret;
}


int
FFGetNewLine(
        FILE *f,
        char *buff,
        size_t buff_len
        )
{
    /* buff needs to be atleast 2 to support 1 char and 1 null terminator */
    if(!f || !buff || buff_len < 2 || buff_len > INT_MAX)
    {   return -2;
    }

    if(!fgets(buff, (int)buff_len, f))
    {   return ferror(f) ? -2 : 1;
    }

    char *nl = strchr(buff, '\n');

    if(nl)
    {   
        *nl = '\0';
        return 0;
    }

    int ch = fgetc(f);

    if(ch == '\n' || (ch == EOF && !ferror(f)))
    {   return 0;
    }

    /* discard the rest */
    while(ch != '\n' && ch != EOF)
    {   ch = fgetc(f);
    }

    return ferror(f) ? -2 : -1;
}

int
FFLockFileRead(
        int file_descriptor,
        bool allow_blocking
        )
{
    struct flock lock = {0};
    int lock_mode;

    lock.l_type = F_RDLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = 0;
    lock.l_len = 0;


    if(allow_blocking)
    {   lock_mode = F_SETLKW;
    }
    else
    {   lock_mode = F_SETLK;
    }

    return fcntl(file_descriptor, lock_mode, &lock);
}

int
FFUnlockFileRead(
        int file_descriptor
        )
{
    struct flock lock = {0};

    lock.l_type = F_UNLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = 0;
    lock.l_len = 0;

    return fcntl(file_descriptor, F_SETLK, &lock);
}

int
FFLockFileWrite(
        int file_descriptor,
        bool allow_blocking
        )
{
    struct flock lock = {0};
    int lock_mode;

    lock.l_type = F_WRLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = 0;
    lock.l_len = 0;

    if(allow_blocking)
    {   lock_mode = F_SETLKW;
    }
    else
    {   lock_mode = F_SETLK;
    }

    return fcntl(file_descriptor, lock_mode, &lock);
}


int
FFUnlockFileWrite(
        int file_descriptor
        )
{
    struct flock lock = {0};

    lock.l_type = F_UNLCK;
    lock.l_whence = SEEK_SET;
    lock.l_start = 0;
    lock.l_len = 0;

    return fcntl(file_descriptor, F_SETLK, &lock);
}

