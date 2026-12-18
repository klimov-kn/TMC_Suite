//  TmcShellKeys.h : the keys of the kernel (/Arb, /GPU ...) spoilt by Git Bash (дефект 193)
//
//  Git Bash (MSYS) takes a word that begins with "/" for a path and gives the program
//  "C:/Program Files/Git/Arb" instead of "/Arb" (and "D:/" instead of "/d"). The kernel did not see the
//  key and stayed open instead of the batch run. The keys are put back into __argv; a word is taken for
//  a key only if its last part is a key of the kernel and there is no such file.
#ifndef TMC_SHELLKEYS_H
#define TMC_SHELLKEYS_H

//  Returns the command line without the program name: csCmdLine as it was if nothing was spoilt.
static inline CString TmcRestoreShellKeys( const char *pszCmdLine )
{
	static char szKeys[6][8] = { "/Ar", "/Arb", "/Time", "/GPU", "/CPU", "/d" };
	BOOL bFound = FALSE;
	int i, k;

	for( i = 1; i < __argc; i++ )
	{
		const char *p = __argv[i];
		if( !isalpha( (unsigned char)p[0] )||( p[0] == '\0' )||( p[1] != ':' )||( p[2] != '/' ) ) continue;
		if( _stricmp( p, "D:/" ) == 0 )
		{
			__argv[i] = szKeys[5];
			bFound = TRUE;
			continue;
		};
		const char *pszLast = strrchr( p, '/' );
		for( k = 0; k < 5; k++ )
		{
			if( _stricmp( pszLast, szKeys[k] ) != 0 ) continue;
			if( ::GetFileAttributes( p ) != INVALID_FILE_ATTRIBUTES ) break;
			__argv[i] = szKeys[k];
			bFound = TRUE;
			//  The kernel looks for /GPU and /CPU in the command line of the process, and it is spoilt there.
			if( ( k == 3 )&&( getenv( "TMC_GPU" ) == NULL ) ) _putenv_s( "TMC_GPU", "1" );
			if( k == 4 ) _putenv_s( "TMC_GPU", "0" );
			break;
		};
	};
	if( !bFound ) return CString( pszCmdLine );

	CString cs;
	for( i = 1; i < __argc; i++ )
	{
		BOOL bQuote = ( strpbrk( __argv[i], " \t" ) != NULL );
		if( i > 1 ) cs += " ";
		if( bQuote ) cs += "\"";
		cs += __argv[i];
		if( bQuote ) cs += "\"";
	};
	return cs;
}

#endif
