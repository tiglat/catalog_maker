/*****************************************************************************
**
**  FILE   :	SupportFunc.cpp
**
**  PURPOSE:	
**
**	Author:		Konstantin Polyakov
**
*****************************************************************************/

#include "SupportFunc.h"

#include "stdio.h"
#include "locale.h"
#include <stdlib.h>
#include <algorithm>
#include <string>
#include <regex>

using namespace std;


/*****************************************************************************
Routine:     RemoveFileName
------------------------------------------------------------------------------
Description:
Exclude file name from full path to get just a path

Arguments:
pFullPath   - fully qualified path for a file [INPUT]

Return Value:
    result value
    non zero - success
*****************************************************************************/

BOOL RemoveFileName(char *pFullPath)
{
    //
    char *pFileName = strrchr(pFullPath, '\\');
    
    if (pFileName == NULL) 
        return FALSE;
    
    pFileName[0] = 0;
    return TRUE;
}


/*****************************************************************************
    Routine:     ReadConfigData
------------------------------------------------------------------------------
    Description:
                Reads configuration data from ini file. 

    Arguments:  
                

    Return Value:
                TRUE - success 

*****************************************************************************/

BOOL ReadConfigData()
{
    SetCurrentDirectory( g_pWorkingDir );
    FILE *OptionsFile = fopen( g_pCfgFileName, "r" );

    if ( OptionsFile )
    {
        fread( &g_ViewParam, sizeof(g_ViewParam), 1, OptionsFile );
        if( ferror( OptionsFile ) ) 
        {
            fclose( OptionsFile );
            return FALSE;
        }

        fread( &g_SortParam, sizeof(g_SortParam), 1, OptionsFile );
        if( ferror( OptionsFile ) ) 
        {
            fclose( OptionsFile );
            return FALSE;
        }

        fread( &g_FormatParam, sizeof(g_FormatParam), 1, OptionsFile );

        // an old config file has no OutputFormat field, so validate the value
        if ( g_FormatParam.OutputFormat != CatalogFormat::FORMAT_ALIGNED_TEXT &&
             g_FormatParam.OutputFormat != CatalogFormat::FORMAT_DELIMITED )
        {
            g_FormatParam.OutputFormat = CatalogFormat::FORMAT_ALIGNED_TEXT;
        }
        if( ferror( OptionsFile ) ) 
        {
            fclose( OptionsFile );
            return FALSE;
        }

        fclose( OptionsFile );
    }
    return TRUE;
}
                               




