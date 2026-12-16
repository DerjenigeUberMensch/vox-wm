#include <wordexp.h>
#include <unistd.h>
#include <stdio.h>
#include <fcntl.h>
#include <string.h>


#include "args.h"
#include "config.h"
#include "actions.h"
#include "util.h"
#include "file_util.h"

#include "startupapps.h"

void
ReadStartupApps(
        void
        )
{
    const ArgOpt *skipfile = WMCheckArg(WMArgSkipStartupFile);

    if(skipfile && skipfile->found)
    {
        Debug("Skipping startup file...");
        return;
    }

    enum { ERROR = -1 };
    enum { OVERFLOW_RETURN = -1 };
    enum { PARSER_ERROR = -2 };
    enum { SUCCESS = 0 };
    enum { EOF_RETURN = 1 };

    int status;
    const char *config;

    config = (char *)WMConfigGetPath(WMFileStartup);

    if(!config)
    {
        DebugWarn("Failed to load Startup Apps");
        return;
    }

    if(!FFFileExists(config))
    {
        char *configCpy = strdup(config);

        if(unlikely(!configCpy))
        {
            DebugWarn("Failed to allocate memory for startup config copy");
            return;
        }

        status = FFCreateFile(configCpy);

        free(configCpy);

        if(unlikely(status == EXIT_FAILURE))
        {   DebugWarn("Failed to create empty file for startup config.");
        }
        else
        {   Debug("Created Startup Config! -> %s", config);
        }

        return;
    }

    FILE *fr = fopen(config, "r");

    int fd;

    if(!fr)
    {   return;
    }

    fd = fileno(fr);

    if(fd == ERROR)
    {
        Debug0("fileno");
        fclose(fr);
        return;
    }

    status = FFLockFileRead(fd, true);

    if(status == ERROR)
    {
        fclose(fr);
        return;
    }

    enum { MAX_LENGTH = 1024 };

    char buff[MAX_LENGTH];
    wordexp_t word;
    char *olddir = NULL;

    memset(buff, 0, sizeof(buff));

    olddir = getcwd(NULL, 0);

    /* some apps run from their root dir which would be in .config/vox-wm/startup.cfg or whaever. */
    if(olddir)
    {
        const char *wmfolder = WMConfigGetFolder(WMFolderConfig);

        status = chdir(wmfolder);

        if(status == ERROR)
        {
            free(olddir);
            olddir = NULL;
        }
    }

    while(true)
    {
        status = FFGetNewLine(fr, buff, MAX_LENGTH - 1);

        if(status == EOF_RETURN)
        {   break;
        }

        if(status == OVERFLOW_RETURN)
        {
            Debug0("Overflowed bufer when trying to load startup app");
            continue;
        }
        else if(status == PARSER_ERROR)
        {
            Debug0("Reached Parser error while trying to load statup app");
            continue;
        }

        if(!ASSERT(status == SUCCESS))
        {
            Debug0("Reached invalid state");
            continue;
        }

        memset(&word, 0, sizeof(word));

        status = wordexp(buff, &word, WRDE_NOCMD);

        if(status != 0)
        {
            if(status == WRDE_NOSPACE)
            {   wordfree(&word);
            }

            DebugWarn("Failed to parse %s", buff);
            continue;
        }

        if(word.we_wordc > 0)
        {   ActionSpawnWindow(word.we_wordv[0], (const char **)word.we_wordv);
        }

        wordfree(&word);
    }

    if(olddir)
    {
        status = chdir(olddir);

        if(status == ERROR)
        {   DebugWarn("Unable to rechange dir during ReadStartupApps() function, you may have unexpected program behaviour, it is recommened to restart() " MARK);
        }
    }

    free(olddir);

    FFUnlockFileRead(fd);
    fclose(fr);
}
