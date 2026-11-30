/*
 * The cache for identifiers
 *
 * Copyright 1999 Ryszard Glab <rglab@imid.med.pl>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 * (or visit their website at https://www.gnu.org/licenses/).
 *
 */

#include <string.h>

#include "hbcomp.h"

#define HB_IDENT_TABLE_SIZE  509UL

/* the table is resized when the average number of identifiers
   in one slot is bigger then this value */
#define HB_IDENT_TABLE_LOAD  2

/* create a new identifier or return the existing one
 */
const char * hb_compIdentifierNew( HB_COMP_DECL, const char * szName, int iType )
{
   const char * szIdent;

   szIdent = ( const char * ) hb_hashTableFind( HB_COMP_PARAM->pIdentifiers,
                                                ( const void * ) szName );
   if( ! szIdent )
   {
      /*
       * In the future we may add direct support for static identifiers
       * so it will not be necessary to allocate separate buffer for them
       */
      if( iType == HB_IDENT_COPY || iType == HB_IDENT_STATIC )
         szIdent = hb_strdup( szName );
      else
         szIdent = szName;

      hb_hashTableAdd( HB_COMP_PARAM->pIdentifiers,
                       ( const void * ) szIdent, ( const void * ) szIdent );
      if( hb_hashTableSize( HB_COMP_PARAM->pIdentifiers ) * HB_IDENT_TABLE_LOAD <
          HB_COMP_PARAM->pIdentifiers->nCount )
         HB_COMP_PARAM->pIdentifiers =
                        hb_hashTableResize( HB_COMP_PARAM->pIdentifiers, 0 );
   }
   else if( iType == HB_IDENT_FREE )
      hb_xfree( HB_UNCONST( szName ) );

   return szIdent;
}

/* returns a hash key, FNV-1a hash function (public domain), the sum of
   characters used before gave the same key for many identifiers */
static HB_HASH_FUNC( hb_comp_IdentKey )    /* HB_SIZE func (void *Value, void *Cargo) */
{
   HB_U32 nHash = 0x811C9DC5UL;
   const unsigned char * szName = ( const unsigned char * ) Value;

   while( *szName )
   {
      nHash ^= *szName++;
      nHash = ( HB_U32 ) ( nHash * 0x01000193UL );
   }

   HB_SYMBOL_UNUSED( Cargo );

   /* unsigned arithmetic, HB_SIZE can be signed */
   return ( HB_SIZE ) ( ( HB_MAXUINT ) nHash % ( HB_MAXUINT ) HashPtr->nTableSize );
}

/* deletes an identifier */
static HB_HASH_FUNC( hb_comp_IdentDel )
{
   hb_xfree( HB_UNCONST( Value ) );
   HB_SYMBOL_UNUSED( HashPtr );
   HB_SYMBOL_UNUSED( Cargo );
   return 1;
}

/* compares two identifiers */
static HB_HASH_FUNC( hb_comp_IdentComp )
{
   HB_SYMBOL_UNUSED( HashPtr );
   return strcmp( ( const char * ) Value, ( const char * ) Cargo );
}

/* initialize the hash table for identifiers */
void hb_compIdentifierOpen( HB_COMP_DECL )
{
   HB_COMP_PARAM->pIdentifiers = hb_hashTableCreate( HB_IDENT_TABLE_SIZE,
                     hb_comp_IdentKey, hb_comp_IdentDel, hb_comp_IdentComp );
}

/* release identifiers table */
void hb_compIdentifierClose( HB_COMP_DECL )
{
   if( HB_COMP_PARAM->pIdentifiers )
   {
      hb_hashTableKill( HB_COMP_PARAM->pIdentifiers );
      HB_COMP_PARAM->pIdentifiers = NULL;
   }
}
