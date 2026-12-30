/*
**
**  def_dest.     :  function for includer/definer
**
**  function      :
**                  dest_prep - destroy definer/includer : delete file VR_MAC_FILE_NAME
**  HEDER FILE'S  :
**                  <stdio.h>
**                  <bufm.h>
**
**  LIB           : NO
**
**  OVERLAY       : YES
**
*/

#include <stdio.h>
	 
#include <string.h>
#include <typedef.h>

#include "Prepr1.h"
#include <TmcText.h>



int dest_prep( void )
 {
   char szName[TMC_PATH_BYTES];
   if( strlen( GetCurrentPath() ) + 1 + strlen( vr_mac_file_name() ) >= sizeof(szName) ) return -1;
   sprintf( szName, "%s\\%s", GetCurrentPath(), vr_mac_file_name());

   return( remove( szName ) );    /* delete time-file VR_MAC_FILE_NAME */
   }
