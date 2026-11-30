/*
 * The Hash tables API (C level)
 *
 * Copyright 2007 Przemyslaw Czerpak <druzus / at / priv.onet.pl>
 * Copyright 2026 Alexandre Bencz (hash table with insertion order index)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; see the file LICENSE.txt.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA (or visit https://www.gnu.org/licenses/).
 *
 * As a special exception, the Harbour Project gives permission for
 * additional uses of the text contained in its release of Harbour.
 *
 * The exception is that, if you link the Harbour libraries with other
 * files to produce an executable, this does not by itself cause the
 * resulting executable to be covered by the GNU General Public License.
 * Your use of that executable is in no way restricted on account of
 * linking the Harbour library code into it.
 *
 * This exception does not however invalidate any other reasons why
 * the executable file might be covered by the GNU General Public License.
 *
 * This exception applies only to the code released by the Harbour
 * Project under the name Harbour.  If you copy code from other
 * Harbour Project or Free Software Foundation releases into a copy of
 * Harbour, as the General Public License permits, the exception does
 * not apply to the code that you add in this way.  To avoid misleading
 * anyone as to the status of such modified files, you must delete
 * this exception notice from them.
 *
 * If you write modifications of your own for Harbour, it is your choice
 * whether to permit this exception to apply to your modifications.
 * If you do not wish that, delete this exception notice.
 *
 */

#ifndef _HB_HASH_INTERNAL_
#define _HB_HASH_INTERNAL_
#endif

#include "hbvmopt.h"
#include "hbapi.h"
#include "hbapiitm.h"
#include "hbapierr.h"
#include "hbapilng.h"
#include "hbvm.h"
#include "hbxvm.h"
#include "hbstack.h"
#include "hbdate.h"

/* Hash items are kept in two different ways:
 *
 * 1. Hashes with HB_HASH_BINARY flag (the default) use real hash table.
 *    Pairs are stored in pPairs array. For each pair the hash value of its
 *    key is kept in pnHash[] array and pIndex is an open addressing table
 *    (linear probing) with positions of pairs (+1, 0 means empty slot).
 *    Small hashes do not use pIndex and pnHash and are scanned linearly.
 *    Deleted pairs leave holes (pairs with NIL key). Lookup, insertion
 *    and deletion are O(1) in the average.
 *    With HB_HASH_KEEPORDER (the default) pairs are kept in insertion order.
 *    Holes are removed when the pair array is full or when position of
 *    pairs is needed. The part of the array without holes grows only up to
 *    the requested position, and a Fenwick tree translates positions when
 *    holes cannot be removed cheaply, so positional access is O(log n) or
 *    better also after deleting pairs.
 *    Without HB_HASH_KEEPORDER pairs are not moved and pnOrder[] keeps
 *    their positions in key order. New keys are added at the end of
 *    pnOrder[] and sorted when the order is needed.
 *    HB_HASH_RESORT flag means that keys could be changed (or new pairs
 *    were allocated by hb_hashAllocNewPair()), so hash values, index and
 *    order have to be rebuilt before next access.
 *
 * 2. Other hashes (case insensitive or using codepage collation) use the
 *    sorted array and binary search, because it's not possible to create
 *    hash function compatible with collation rules. When HB_HASH_KEEPORDER
 *    is set, pairs are kept in insertion order and pnPos[] array keeps
 *    the sorted order of pairs.
 */

/* hashes which have up to this number of allocated pairs do not use index */
#define HB_HASH_LINEAR_MAX    8
/* minimal number of allocated pairs */
#define HB_HASH_ALLOC_MIN     4

#define HB_HASH_NOSLOT        ( ( HB_SIZE ) -1 )

/* internal structures for hashes */
typedef struct _HB_HASHPAIR
{
   HB_ITEM key;
   HB_ITEM value;
} HB_HASHPAIR, * PHB_HASHPAIR;

typedef struct _HB_BASEHASH
{
   PHB_HASHPAIR pPairs;       /* pointer to the array of key/value pairs */
   PHB_ITEM     pDefault;     /* default autoadd value */
   HB_SIZE *    pnPos;        /* the sort order for HB_HASH_KEEPORDER in non binary hashes */
   HB_U32 *     pnHash;       /* hash values of keys in binary hashes */
   void *       pIndex;       /* open addressing index in binary hashes */
   HB_SIZE *    pnLive;       /* Fenwick tree with number of pairs (not holes) */
   HB_SIZE *    pnOrder;      /* key order in binary hashes without HB_HASH_KEEPORDER */
   HB_SIZE      nOrdered;     /* number of sorted items in pnOrder */
   HB_SIZE      nSize;        /* size of allocated pair array */
   HB_SIZE      nLen;         /* number of pairs */
   HB_SIZE      nUsed;        /* number of used items in pair array including holes */
   HB_SIZE      nDense;       /* number of leading pairs without holes */
   HB_SIZE      nScan;        /* pairs from nDense to nScan are holes */
   HB_SIZE      nMask;        /* number of index slots - 1 */
   int          iIdxWidth;    /* size of index slot in bytes */
   int          iFlags;       /* hash item flags */

} HB_BASEHASH, * PHB_BASEHASH;

#define HB_HASH_ISBINARY( p )    ( ( ( p )->iFlags & HB_HASH_BINARY ) != 0 )
#define HB_HASH_ISHOLE( p, n )   HB_IS_NIL( &( p )->pPairs[ n ].key )


/* clear items of the pair which has been already removed from the hash,
 * it can execute object destructors which may access the hash
 */
static void hb_hashPairClear( PHB_HASHPAIR pPair )
{
   if( HB_IS_COMPLEX( &pPair->key ) )
      hb_itemClear( &pPair->key );
   if( HB_IS_COMPLEX( &pPair->value ) )
      hb_itemClear( &pPair->value );
}

static void hb_hashLiveFree( PHB_BASEHASH pBaseHash )
{
   if( pBaseHash->pnLive )
   {
      hb_xfree( pBaseHash->pnLive );
      pBaseHash->pnLive = NULL;
   }
}

static void hb_hashFreeArrays( PHB_BASEHASH pBaseHash )
{
   hb_hashLiveFree( pBaseHash );
   if( pBaseHash->pIndex )
   {
      hb_xfree( pBaseHash->pIndex );
      pBaseHash->pIndex = NULL;
   }
   pBaseHash->nMask = 0;
   if( pBaseHash->pnHash )
   {
      hb_xfree( pBaseHash->pnHash );
      pBaseHash->pnHash = NULL;
   }
   if( pBaseHash->pnPos )
   {
      hb_xfree( pBaseHash->pnPos );
      pBaseHash->pnPos = NULL;
   }
   if( pBaseHash->pPairs )
   {
      hb_xfree( pBaseHash->pPairs );
      pBaseHash->pPairs = NULL;
   }
   if( pBaseHash->pnOrder )
   {
      hb_xfree( pBaseHash->pnOrder );
      pBaseHash->pnOrder = NULL;
   }
   pBaseHash->nSize = pBaseHash->nUsed = pBaseHash->nDense = pBaseHash->nScan = 0;
   pBaseHash->nOrdered = 0;
}

/* This releases hash when called from the garbage collector */
static HB_GARBAGE_FUNC( hb_hashGarbageRelease )
{
   PHB_BASEHASH pBaseHash = ( PHB_BASEHASH ) Cargo;

   HB_TRACE( HB_TR_INFO, ( "hb_hashGarbageRelease(%p)", ( void * ) pBaseHash ) );

   if( pBaseHash->nSize > 0 )
   {
      while( pBaseHash->nUsed )
      {
         PHB_ITEM pKey, pVal;

         pBaseHash->nUsed--;
         pKey = &pBaseHash->pPairs[ pBaseHash->nUsed ].key;
         pVal = &pBaseHash->pPairs[ pBaseHash->nUsed ].value;
         if( HB_IS_NIL( pKey ) && HB_IS_NIL( pVal ) )
            continue;
         if( pBaseHash->nLen )
            pBaseHash->nLen--;

         /* small hack for buggy destructors in hash items */
         pBaseHash->iFlags |= HB_HASH_RESORT;

         if( HB_IS_ARRAY( pVal ) || HB_IS_HASH( pVal ) )
         {
            /* nested arrays and hashes are released in a loop */
            hb_nestedRelease( pVal );
            if( HB_IS_COMPLEX( pKey ) )
               hb_itemClear( pKey );
         }
         else if( HB_IS_GCITEM( pKey ) && HB_IS_GCITEM( pVal ) )
         {
            HB_STACK_TLS_PRELOAD

            hb_itemRawMove( hb_stackAllocItem(), pVal );
            hb_itemClear( pKey );
            hb_stackPop();
         }
         else
         {
            if( HB_IS_COMPLEX( pKey ) )
               hb_itemClear( pKey );
            if( HB_IS_COMPLEX( pVal ) )
               hb_itemClear( pVal );
         }
      }
      pBaseHash->nLen = 0;
      hb_hashFreeArrays( pBaseHash );
   }

   if( pBaseHash->pDefault )
   {
      PHB_ITEM pDefault = pBaseHash->pDefault;
      pBaseHash->pDefault = NULL;
      if( HB_IS_ARRAY( pDefault ) || HB_IS_HASH( pDefault ) )
         hb_nestedRelease( pDefault );
      hb_itemRelease( pDefault );
   }
}

/* functions used by hb_nestedRelease() to release nested arrays and
 * hashes in a loop instead of recursive calls
 */

/* takes the last reference to the hash if it can be released by
 * hb_nestedRelease(), GC will not release it then
 */
HB_BOOL hb_hashReleaseDefer( PHB_BASEHASH pBaseHash )
{
   return ( pBaseHash->nLen != 0 || pBaseHash->pDefault != NULL ) &&
          hb_gcRefDeferFree( pBaseHash );
}

/* returns the next item of hash taken by hb_hashReleaseDefer() which
 * has to be released, the caller has to set it to NIL (or clear it)
 */
PHB_ITEM hb_hashReleaseNext( PHB_BASEHASH pBaseHash )
{
   while( pBaseHash->nUsed )
   {
      PHB_HASHPAIR pPair = &pBaseHash->pPairs[ pBaseHash->nUsed - 1 ];

      if( ! HB_IS_NIL( &pPair->value ) )
         return &pPair->value;
      if( ! HB_IS_NIL( &pPair->key ) )
         return &pPair->key;
      pBaseHash->nUsed--;
   }
   /* default value can be nested array or hash too, the item itself
      is released later by hb_hashGarbageRelease() */
   if( pBaseHash->pDefault && ! HB_IS_NIL( pBaseHash->pDefault ) )
      return pBaseHash->pDefault;
   return NULL;
}

/* frees internal arrays of the hash when all items are released */
void hb_hashReleaseFinish( PHB_BASEHASH pBaseHash )
{
   pBaseHash->nLen = 0;
   hb_hashFreeArrays( pBaseHash );
}

static HB_GARBAGE_FUNC( hb_hashGarbageMark )
{
   PHB_BASEHASH pBaseHash = ( PHB_BASEHASH ) Cargo;

   HB_TRACE( HB_TR_INFO, ( "hb_hashMarkGarbage(%p)", ( void * ) pBaseHash ) );

   if( pBaseHash->nUsed > 0 )
   {
      PHB_HASHPAIR pPairs = pBaseHash->pPairs;
      HB_SIZE nUsed = pBaseHash->nUsed;

      while( nUsed-- )
      {
         if( HB_IS_GCITEM( &pPairs[ nUsed ].key ) )
            hb_gcItemRef( &pPairs[ nUsed ].key );
         if( HB_IS_GCITEM( &pPairs[ nUsed ].value ) )
            hb_gcItemRef( &pPairs[ nUsed ].value );
      }
   }
   if( pBaseHash->pDefault )
      hb_gcMark( pBaseHash->pDefault );
}

static const HB_GC_FUNCS s_gcHashFuncs =
{
   hb_hashGarbageRelease,
   hb_hashGarbageMark
};

/* compares integer and double numbers, returns -1, 0 or 1,
 * NaN is greater than any other number and it's equal to NaN
 */
static int hb_hashNumCmp( PHB_ITEM pKey1, PHB_ITEM pKey2 )
{
   if( HB_IS_NUMINT( pKey1 ) && HB_IS_NUMINT( pKey2 ) )
   {
      HB_MAXINT n1 = HB_ITEM_GET_NUMINTRAW( pKey1 ),
                n2 = HB_ITEM_GET_NUMINTRAW( pKey2 );
      return n1 < n2 ? -1 : ( n1 > n2 ? 1 : 0 );
   }
   else if( HB_IS_NUMINT( pKey1 ) || HB_IS_NUMINT( pKey2 ) )
   {
      /* compare integer and double number exactly, conversion of big
       * integer numbers to double could lose precision
       */
      HB_MAXINT n;
      double d;
      int iSign, iResult;

      if( HB_IS_NUMINT( pKey1 ) )
      {
         n = HB_ITEM_GET_NUMINTRAW( pKey1 );
         d = pKey2->item.asDouble.value;
         iSign = 1;
      }
      else
      {
         n = HB_ITEM_GET_NUMINTRAW( pKey2 );
         d = pKey1->item.asDouble.value;
         iSign = -1;
      }

      if( d != d )   /* NaN */
         iResult = -1;
      else if( d >= -( double ) HB_VMLONG_MIN )
         iResult = -1;
      else if( d < ( double ) HB_VMLONG_MIN )
         iResult = 1;
      else
      {
         HB_MAXINT nd = ( HB_MAXINT ) d;   /* truncated toward zero */

         if( n < nd )
            iResult = -1;
         else if( n > nd )
            iResult = 1;
         else
         {
            double dFract = d - ( double ) nd;
            iResult = dFract > 0 ? -1 : ( dFract < 0 ? 1 : 0 );
         }
      }
      return iResult * iSign;
   }
   else
   {
      double d1 = pKey1->item.asDouble.value,
             d2 = pKey2->item.asDouble.value;

      if( d1 != d1 || d2 != d2 )   /* NaN */
         return ( d1 != d1 ? 1 : 0 ) - ( d2 != d2 ? 1 : 0 );
      return d1 < d2 ? -1 : ( d1 > d2 ? 1 : 0 );
   }
}

static int hb_hashItemCmp( PHB_ITEM pKey1, PHB_ITEM pKey2, int iFlags )
{
   if( HB_IS_STRING( pKey1 ) )
   {
      if( HB_IS_STRING( pKey2 ) )
      {
         if( iFlags & HB_HASH_BINARY )
            return pKey1->item.asString.length < pKey2->item.asString.length ? -1 :
                 ( pKey1->item.asString.length > pKey2->item.asString.length ? 1 :
                   memcmp( pKey1->item.asString.value,
                           pKey2->item.asString.value,
                           pKey1->item.asString.length ) );
         else if( iFlags & HB_HASH_IGNORECASE )
            return hb_itemStrICmp( pKey1, pKey2, HB_TRUE );
         else
            return hb_itemStrCmp( pKey1, pKey2, HB_TRUE );
      }
      else
         return 1;
   }
   else if( HB_IS_DATETIME( pKey1 ) )
   {
      if( HB_IS_DATETIME( pKey2 ) )
         return pKey1->item.asDateTime.julian < pKey2->item.asDateTime.julian ? -1 :
              ( pKey1->item.asDateTime.julian > pKey2->item.asDateTime.julian ? 1 :
              ( pKey1->item.asDateTime.time < pKey2->item.asDateTime.time ? -1 :
              ( pKey1->item.asDateTime.time > pKey2->item.asDateTime.time ? 1 : 0 ) ) );
      else if( HB_IS_STRING( pKey2 ) )
         return -1;
      else
         return 1;
   }
   else if( HB_IS_POINTER( pKey1 ) )
   {
      if( HB_IS_POINTER( pKey2 ) )
         return pKey1->item.asPointer.value < pKey2->item.asPointer.value ? -1 :
              ( pKey1->item.asPointer.value > pKey2->item.asPointer.value ? 1 : 0 );
      else if( HB_IS_STRING( pKey2 ) || HB_IS_DATETIME( pKey2 ) )
         return -1;
      else
         return 1;
   }
   else if( HB_IS_NUMERIC( pKey1 ) && HB_IS_NUMERIC( pKey2 ) )
      return hb_hashNumCmp( pKey1, pKey2 );

   return -1;
}

/* equality of keys in binary hashes, it has to be compatible
 * with hb_hashItemCmp() and with hb_hashKeyHash()
 */
static HB_BOOL hb_hashKeyEqual( PHB_ITEM pKey1, PHB_ITEM pKey2 )
{
   if( HB_IS_STRING( pKey1 ) )
      return HB_IS_STRING( pKey2 ) &&
             pKey1->item.asString.length == pKey2->item.asString.length &&
             memcmp( pKey1->item.asString.value, pKey2->item.asString.value,
                     pKey1->item.asString.length ) == 0;
   else if( HB_IS_STRING( pKey2 ) )
      return HB_FALSE;
   else if( HB_IS_NUMINT( pKey1 ) && HB_IS_NUMINT( pKey2 ) )
      return HB_ITEM_GET_NUMINTRAW( pKey1 ) == HB_ITEM_GET_NUMINTRAW( pKey2 );
   return hb_hashItemCmp( pKey1, pKey2, HB_HASH_BINARY ) == 0;
}

/* hash function: HalfSipHash-1-3 (SipHash variant with 32-bit words,
 * public domain, by Jean-Philippe Aumasson). It needs only 32-bit integers
 * so it works in all builds. Keyed hash function protects against hash
 * flooding (many keys with the same hash value sent by attacker, e.g. in
 * JSON data). The key is initialized at HVM startup and it's not visible
 * for users because iteration order never depends on hash values.
 */
#define HB_HASH_ROTL32( x, r )   ( ( HB_U32 ) ( ( x ) << ( r ) ) | ( ( x ) >> ( 32 - ( r ) ) ) )

#define HB_HASH_SIPROUND( v0, v1, v2, v3 ) \
   do { \
      v0 += v1; v1 = HB_HASH_ROTL32( v1, 5 ); v1 ^= v0; v0 = HB_HASH_ROTL32( v0, 16 ); \
      v2 += v3; v3 = HB_HASH_ROTL32( v3, 8 ); v3 ^= v2; \
      v0 += v3; v3 = HB_HASH_ROTL32( v3, 7 ); v3 ^= v0; \
      v2 += v1; v1 = HB_HASH_ROTL32( v1, 13 ); v1 ^= v2; v2 = HB_HASH_ROTL32( v2, 16 ); \
   } while( 0 )

static HB_BOOL s_fHashKeyInit = HB_FALSE;
static HB_U32  s_uiHashKey0 = 0x3A1E2C17UL;
static HB_U32  s_uiHashKey1 = 0x6B5D0F49UL;

static HB_U32 hb_hashFMix( HB_U32 h )
{
   h ^= h >> 16;
   h = ( HB_U32 ) ( h * 0x85EBCA6BUL );
   h ^= h >> 13;
   h = ( HB_U32 ) ( h * 0xC2B2AE35UL );
   h ^= h >> 16;
   return h;
}

/* initializes the key of hash function, it's called once at HVM startup
 * before any hash is created, the key cannot change later
 */
void hb_hashInit( void )
{
   if( ! s_fHashKeyInit )
   {
      HB_MAXUINT nTime = hb_dateMilliSeconds();
      HB_PTRUINT nAddr1 = ( HB_PTRUINT ) &nTime,
                 nAddr2 = ( HB_PTRUINT ) &s_uiHashKey0;

      s_uiHashKey0 = hb_hashFMix( ( HB_U32 ) nTime ^ ( HB_U32 ) nAddr1 ^ 0x5BD1E995UL );
      s_uiHashKey1 = hb_hashFMix( ( HB_U32 ) ( ( nTime >> 16 ) >> 16 ) ^
                                  ( HB_U32 ) ( ( nAddr1 >> 16 ) >> 16 ) ^
                                  ( HB_U32 ) nAddr2 ^ ( HB_U32 ) ( ( nAddr2 >> 16 ) >> 16 ) ^
                                  s_uiHashKey0 );
      s_fHashKeyInit = HB_TRUE;
   }
}

static HB_U32 hb_hashBytes( const void * pData, HB_SIZE nLen )
{
   const HB_BYTE * pBytes = ( const HB_BYTE * ) pData;
   HB_U32 v0 = s_uiHashKey0, v1 = s_uiHashKey1,
          v2 = 0x6C796765UL ^ s_uiHashKey0, v3 = 0x74656462UL ^ s_uiHashKey1,
          b = ( HB_U32 ) ( ( HB_U32 ) nLen << 24 );

   while( nLen >= 4 )
   {
      HB_U32 m = HB_GET_LE_UINT32( pBytes );

      v3 ^= m;
      HB_HASH_SIPROUND( v0, v1, v2, v3 );
      v0 ^= m;
      pBytes += 4;
      nLen -= 4;
   }
   if( nLen > 2 )
      b |= ( HB_U32 ) pBytes[ 2 ] << 16;
   if( nLen > 1 )
      b |= ( HB_U32 ) pBytes[ 1 ] << 8;
   if( nLen > 0 )
      b |= ( HB_U32 ) pBytes[ 0 ];

   v3 ^= b;
   HB_HASH_SIPROUND( v0, v1, v2, v3 );
   v0 ^= b;
   v2 ^= 0xFF;
   HB_HASH_SIPROUND( v0, v1, v2, v3 );
   HB_HASH_SIPROUND( v0, v1, v2, v3 );
   HB_HASH_SIPROUND( v0, v1, v2, v3 );

   return v1 ^ v3;
}

/* hash of two 32-bit numbers, used for numeric, date and pointer keys */
static HB_U32 hb_hashUInt2( HB_U32 uiLow, HB_U32 uiHigh )
{
   HB_BYTE buffer[ 8 ];

   HB_PUT_LE_UINT32( buffer, uiLow );
   HB_PUT_LE_UINT32( buffer + 4, uiHigh );
   return hb_hashBytes( buffer, 8 );
}

/* double shift to avoid undefined behavior when the value is 32-bit */
#define HB_HASH_HIGH32( n )   ( ( HB_U32 ) ( ( ( n ) >> 16 ) >> 16 ) )

static HB_U32 hb_hashKeyHash( PHB_ITEM pKey )
{
   if( HB_IS_STRING( pKey ) )
      return hb_hashBytes( pKey->item.asString.value, pKey->item.asString.length );
   else if( HB_IS_NUMINT( pKey ) )
   {
      HB_MAXUINT nValue = ( HB_MAXUINT ) HB_ITEM_GET_NUMINTRAW( pKey );
      return hb_hashUInt2( ( HB_U32 ) nValue, HB_HASH_HIGH32( nValue ) );
   }
   else if( HB_IS_DOUBLE( pKey ) )
   {
      double d = pKey->item.asDouble.value;

      if( d != d )   /* NaN */
         return hb_hashUInt2( 0, 0x7FF80000UL );
      /* integer values are hashed like integer numbers to be equal
         to them, it also normalizes -0.0 */
      if( d >= ( double ) HB_VMLONG_MIN && d < -( double ) HB_VMLONG_MIN &&
          ( double ) ( HB_MAXINT ) d == d )
      {
         HB_MAXUINT nValue = ( HB_MAXUINT ) ( HB_MAXINT ) d;
         return hb_hashUInt2( ( HB_U32 ) nValue, HB_HASH_HIGH32( nValue ) );
      }
      return hb_hashBytes( &d, sizeof( d ) );
   }
   else if( HB_IS_DATETIME( pKey ) )
      return hb_hashUInt2( ( HB_U32 ) pKey->item.asDateTime.julian,
                           ( HB_U32 ) pKey->item.asDateTime.time );
   else if( HB_IS_POINTER( pKey ) )
   {
      HB_PTRUINT nValue = ( HB_PTRUINT ) pKey->item.asPointer.value;
      return hb_hashUInt2( ( HB_U32 ) nValue, HB_HASH_HIGH32( nValue ) );
   }

   return 0;
}

/* index of binary hashes */

static HB_SIZE hb_hashIdxGet( PHB_BASEHASH pBaseHash, HB_SIZE nSlot )
{
   switch( pBaseHash->iIdxWidth )
   {
      case 1:
         return ( ( HB_U8 * ) pBaseHash->pIndex )[ nSlot ];
      case 2:
         return ( ( HB_U16 * ) pBaseHash->pIndex )[ nSlot ];
      case 4:
         return ( ( HB_U32 * ) pBaseHash->pIndex )[ nSlot ];
   }
   return ( ( HB_SIZE * ) pBaseHash->pIndex )[ nSlot ];
}

static void hb_hashIdxSet( PHB_BASEHASH pBaseHash, HB_SIZE nSlot, HB_SIZE nValue )
{
   switch( pBaseHash->iIdxWidth )
   {
      case 1:
         ( ( HB_U8 * ) pBaseHash->pIndex )[ nSlot ] = ( HB_U8 ) nValue;
         break;
      case 2:
         ( ( HB_U16 * ) pBaseHash->pIndex )[ nSlot ] = ( HB_U16 ) nValue;
         break;
      case 4:
         ( ( HB_U32 * ) pBaseHash->pIndex )[ nSlot ] = ( HB_U32 ) nValue;
         break;
      default:
         ( ( HB_SIZE * ) pBaseHash->pIndex )[ nSlot ] = nValue;
   }
}

/* returns free slot for a key which is not in the index */
static HB_SIZE hb_hashIdxFree( PHB_BASEHASH pBaseHash, HB_U32 uiHash )
{
   HB_SIZE nSlot = ( HB_SIZE ) uiHash & pBaseHash->nMask;

   while( hb_hashIdxGet( pBaseHash, nSlot ) != 0 )
      nSlot = ( nSlot + 1 ) & pBaseHash->nMask;

   return nSlot;
}

/* returns index slot of the pair at given position */
static HB_SIZE hb_hashIdxFind( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_SIZE nSlot = ( HB_SIZE ) pBaseHash->pnHash[ nPos ] & pBaseHash->nMask;

   while( hb_hashIdxGet( pBaseHash, nSlot ) != nPos + 1 )
      nSlot = ( nSlot + 1 ) & pBaseHash->nMask;

   return nSlot;
}

/* allocates empty index and hash value array for current size of pair
 * array or frees them for small hashes, returns HB_TRUE when hash value
 * array has been allocated
 */
static HB_BOOL hb_hashIdxAlloc( PHB_BASEHASH pBaseHash )
{
   HB_BOOL fNewHashes = HB_FALSE;

   if( pBaseHash->nSize <= HB_HASH_LINEAR_MAX )
   {
      if( pBaseHash->pIndex )
      {
         hb_xfree( pBaseHash->pIndex );
         pBaseHash->pIndex = NULL;
      }
      if( pBaseHash->pnHash )
      {
         hb_xfree( pBaseHash->pnHash );
         pBaseHash->pnHash = NULL;
      }
      pBaseHash->nMask = 0;
   }
   else
   {
      HB_SIZE nSlots = 16;
      int iWidth;

      if( pBaseHash->pnHash == NULL )
      {
         pBaseHash->pnHash = ( HB_U32 * ) hb_xgrab( pBaseHash->nSize * sizeof( HB_U32 ) );
         fNewHashes = HB_TRUE;
      }

      /* load factor is never bigger then 2/3 */
      while( nSlots < pBaseHash->nSize + ( pBaseHash->nSize >> 1 ) )
         nSlots <<= 1;

      /* index keeps pair positions + 1 */
      if( pBaseHash->nSize < 0xFF )
         iWidth = 1;
      else if( pBaseHash->nSize < 0xFFFF )
         iWidth = 2;
      else if( ( ( pBaseHash->nSize >> 16 ) >> 16 ) == 0 )
         iWidth = 4;
      else
         iWidth = ( int ) sizeof( HB_SIZE );

      if( pBaseHash->pIndex == NULL || nSlots != pBaseHash->nMask + 1 ||
          iWidth != pBaseHash->iIdxWidth )
      {
         if( pBaseHash->pIndex )
            hb_xfree( pBaseHash->pIndex );
         pBaseHash->pIndex = hb_xgrab( nSlots * ( HB_SIZE ) iWidth );
      }
      memset( pBaseHash->pIndex, 0, nSlots * ( HB_SIZE ) iWidth );
      pBaseHash->nMask = nSlots - 1;
      pBaseHash->iIdxWidth = iWidth;
   }
   return fNewHashes;
}

/* rebuilds index of pairs with unique keys */
static void hb_hashIdxBuild( PHB_BASEHASH pBaseHash, HB_BOOL fHashes )
{
   if( hb_hashIdxAlloc( pBaseHash ) )
      fHashes = HB_TRUE;
   if( pBaseHash->pIndex )
   {
      HB_SIZE nPos;

      for( nPos = 0; nPos < pBaseHash->nUsed; ++nPos )
      {
         if( ! HB_HASH_ISHOLE( pBaseHash, nPos ) )
         {
            if( fHashes )
               pBaseHash->pnHash[ nPos ] = hb_hashKeyHash( &pBaseHash->pPairs[ nPos ].key );
            hb_hashIdxSet( pBaseHash,
                           hb_hashIdxFree( pBaseHash, pBaseHash->pnHash[ nPos ] ),
                           nPos + 1 );
         }
      }
   }
}

/* removes pair from the index, uses backward shift deletion
 * so the index never contains deleted slots
 */
static void hb_hashIdxRemove( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_SIZE nMask = pBaseHash->nMask, nSlot, nNext;

   nNext = nSlot = hb_hashIdxFind( pBaseHash, nPos );
   for( ;; )
   {
      HB_SIZE nIdx, nHome;

      nNext = ( nNext + 1 ) & nMask;
      nIdx = hb_hashIdxGet( pBaseHash, nNext );
      if( nIdx == 0 )
         break;
      nHome = ( HB_SIZE ) pBaseHash->pnHash[ nIdx - 1 ] & nMask;
      /* the pair stays when its home slot is cyclically in (nSlot, nNext] */
      if( nSlot <= nNext ? ( nSlot < nHome && nHome <= nNext ) :
                           ( nSlot < nHome || nHome <= nNext ) )
         continue;
      hb_hashIdxSet( pBaseHash, nSlot, nIdx );
      nSlot = nNext;
   }
   hb_hashIdxSet( pBaseHash, nSlot, 0 );
}

/* binary hashes
 *
 * Pairs [0, nDense) do not contain holes, pairs [nDense, nScan) are holes
 * and pairs [nScan, nUsed) may contain holes. Positional access moves pairs
 * only to the requested position, so deleting pairs in FOR EACH loop or
 * deleting the first pair in a loop does not move all pairs each time.
 */

/* Fenwick tree (binary indexed tree) with number of pairs in pair array,
 * it's created when holes exist and position of pair far from the dense
 * part is needed, it allows to translate positions in O(log n) time
 */

#define HB_HASH_LOWBIT( n )   ( ( n ) & ( ~( n ) + 1 ) )

static void hb_hashLiveUpdate( PHB_BASEHASH pBaseHash, HB_SIZE nPos, HB_BOOL fAdd )
{
   HB_SIZE n;

   for( n = nPos + 1; n <= pBaseHash->nSize; n += HB_HASH_LOWBIT( n ) )
   {
      if( fAdd )
         pBaseHash->pnLive[ n ]++;
      else
         pBaseHash->pnLive[ n ]--;
   }
}

static void hb_hashLiveBuild( PHB_BASEHASH pBaseHash )
{
   HB_SIZE n, m, nSize = pBaseHash->nSize;

   pBaseHash->pnLive = ( HB_SIZE * ) hb_xgrab( ( nSize + 1 ) * sizeof( HB_SIZE ) );
   pBaseHash->pnLive[ 0 ] = 0;
   for( n = 1; n <= nSize; ++n )
      pBaseHash->pnLive[ n ] = ( n <= pBaseHash->nUsed &&
                                 ! HB_HASH_ISHOLE( pBaseHash, n - 1 ) ) ? 1 : 0;
   for( n = 1; n <= nSize; ++n )
   {
      m = n + HB_HASH_LOWBIT( n );
      if( m <= nSize )
         pBaseHash->pnLive[ m ] += pBaseHash->pnLive[ n ];
   }
}

/* returns position in pair array of the pair with given index (0 based) */
static HB_SIZE hb_hashLiveFind( PHB_BASEHASH pBaseHash, HB_SIZE nIndex )
{
   HB_SIZE nPos = 0, nStep = 1, nRest = nIndex + 1;

   if( pBaseHash->pnLive == NULL )
      hb_hashLiveBuild( pBaseHash );

   while( ( nStep << 1 ) <= pBaseHash->nSize )
      nStep <<= 1;
   for( ; nStep; nStep >>= 1 )
   {
      if( nPos + nStep <= pBaseHash->nSize && pBaseHash->pnLive[ nPos + nStep ] < nRest )
      {
         nPos += nStep;
         nRest -= pBaseHash->pnLive[ nPos ];
      }
   }
   return nPos;
}

/* returns index (0 based) of the pair at given position in pair array */
static HB_SIZE hb_hashLiveRank( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_SIZE n, nCount = 0;

   if( nPos < pBaseHash->nDense || pBaseHash->nUsed == pBaseHash->nLen )
      return nPos;

   if( pBaseHash->pnLive == NULL )
      hb_hashLiveBuild( pBaseHash );

   for( n = nPos + 1; n > 0; n -= HB_HASH_LOWBIT( n ) )
      nCount += pBaseHash->pnLive[ n ];

   return nCount - 1;
}

static void hb_hashBinCompact( PHB_BASEHASH pBaseHash );
static void hb_hashOrdBuild( PHB_BASEHASH pBaseHash );
static void hb_hashOrdInsert( PHB_BASEHASH pBaseHash, HB_SIZE nPos );
static void hb_hashOrdResolve( PHB_BASEHASH pBaseHash );
static void hb_hashOrdRemove( PHB_BASEHASH pBaseHash, HB_SIZE nPos );

/* moves pair to the hole at lower position */
static void hb_hashBinMove( PHB_BASEHASH pBaseHash, HB_SIZE nFrom, HB_SIZE nTo )
{
   memcpy( pBaseHash->pPairs + nTo, pBaseHash->pPairs + nFrom, sizeof( HB_HASHPAIR ) );
   pBaseHash->pPairs[ nFrom ].key.type = HB_IT_NIL;
   pBaseHash->pPairs[ nFrom ].value.type = HB_IT_NIL;
   if( pBaseHash->pIndex )
   {
      hb_hashIdxSet( pBaseHash, hb_hashIdxFind( pBaseHash, nFrom ), nTo + 1 );
      pBaseHash->pnHash[ nTo ] = pBaseHash->pnHash[ nFrom ];
   }
   if( pBaseHash->pnLive )
   {
      hb_hashLiveUpdate( pBaseHash, nFrom, HB_FALSE );
      hb_hashLiveUpdate( pBaseHash, nTo, HB_TRUE );
   }
}

/* removes holes from the first nCount pairs */
static void hb_hashBinMakeDense( PHB_BASEHASH pBaseHash, HB_SIZE nCount )
{
   /* positions will not be needed after full compaction */
   if( nCount >= pBaseHash->nLen )
      hb_hashLiveFree( pBaseHash );

   while( pBaseHash->nDense < nCount )
   {
      while( pBaseHash->nScan < pBaseHash->nUsed &&
             HB_HASH_ISHOLE( pBaseHash, pBaseHash->nScan ) )
         pBaseHash->nScan++;
      if( pBaseHash->nScan >= pBaseHash->nUsed )
         break;
      if( pBaseHash->nScan != pBaseHash->nDense )
         hb_hashBinMove( pBaseHash, pBaseHash->nScan, pBaseHash->nDense );
      pBaseHash->nDense++;
      pBaseHash->nScan++;
   }
   if( pBaseHash->nDense >= pBaseHash->nLen )
      /* all other pairs are holes */
      pBaseHash->nUsed = pBaseHash->nScan = pBaseHash->nDense;
}

static void hb_hashBinResize( PHB_BASEHASH pBaseHash, HB_SIZE nNewSize )
{
   HB_BOOL fHashes = HB_FALSE;

   if( nNewSize < pBaseHash->nUsed )
   {
      if( pBaseHash->iFlags & HB_HASH_RESORT )
         return;
      hb_hashBinCompact( pBaseHash );
      if( nNewSize < pBaseHash->nUsed )
         return;
   }

   if( nNewSize == 0 )
      hb_hashFreeArrays( pBaseHash );
   else if( nNewSize != pBaseHash->nSize )
   {
      hb_hashLiveFree( pBaseHash );
      if( pBaseHash->nSize )
         pBaseHash->pPairs = ( PHB_HASHPAIR ) hb_xrealloc( pBaseHash->pPairs,
                                          nNewSize * sizeof( HB_HASHPAIR ) );
      else
         pBaseHash->pPairs = ( PHB_HASHPAIR ) hb_xgrab( nNewSize * sizeof( HB_HASHPAIR ) );

      if( pBaseHash->pnHash )
      {
         if( nNewSize > HB_HASH_LINEAR_MAX )
            pBaseHash->pnHash = ( HB_U32 * ) hb_xrealloc( pBaseHash->pnHash,
                                             nNewSize * sizeof( HB_U32 ) );
         else
         {
            hb_xfree( pBaseHash->pnHash );
            pBaseHash->pnHash = NULL;
         }
      }
      else
         fHashes = HB_TRUE;

      if( pBaseHash->pnOrder )
         pBaseHash->pnOrder = ( HB_SIZE * ) hb_xrealloc( pBaseHash->pnOrder,
                                            nNewSize * sizeof( HB_SIZE ) );

      while( pBaseHash->nSize < nNewSize )
      {
         pBaseHash->pPairs[ pBaseHash->nSize ].key.type = HB_IT_NIL;
         pBaseHash->pPairs[ pBaseHash->nSize ].value.type = HB_IT_NIL;
         pBaseHash->nSize++;
      }
      pBaseHash->nSize = nNewSize;

      if( pBaseHash->iFlags & HB_HASH_RESORT )
      {
         /* hash values will be calculated later, keep arrays consistent
            with the size of pair array */
         if( pBaseHash->pnHash == NULL && nNewSize > HB_HASH_LINEAR_MAX )
            pBaseHash->pnHash = ( HB_U32 * ) hb_xgrab( nNewSize * sizeof( HB_U32 ) );
      }
      else
      {
         hb_hashIdxBuild( pBaseHash, fHashes );
         if( ( pBaseHash->iFlags & HB_HASH_KEEPORDER ) == 0 )
         {
            if( pBaseHash->pnOrder == NULL )
               hb_hashOrdBuild( pBaseHash );
         }
         else if( pBaseHash->nUsed != pBaseHash->nLen )
            /* holes are still there, reading the hash should not change it */
            hb_hashLiveBuild( pBaseHash );
      }
   }
}

/* makes place for new pair at the end of pair array */
static void hb_hashBinGrow( PHB_BASEHASH pBaseHash )
{
   if( ( pBaseHash->iFlags & HB_HASH_RESORT ) == 0 &&
       pBaseHash->nLen <= pBaseHash->nSize - ( pBaseHash->nSize >> 2 ) &&
       pBaseHash->nUsed > pBaseHash->nLen )
      /* at least 1/4 of pairs are holes */
      hb_hashBinCompact( pBaseHash );
   else
      hb_hashBinResize( pBaseHash, pBaseHash->nSize < HB_HASH_ALLOC_MIN ?
                        HB_HASH_ALLOC_MIN : pBaseHash->nSize + ( pBaseHash->nSize >> 1 ) );
}

/* recalculates hash values and index after keys have been changed or
 * new pairs have been added by hb_hashAllocNewPair(), when the same key
 * is found more then once the last value is used
 */
static void hb_hashBinRehash( PHB_BASEHASH pBaseHash )
{
   HB_STACK_TLS_PRELOAD
   HB_SIZE nPos, nRelease = 0;

   pBaseHash->iFlags &= ~HB_HASH_RESORT;
   pBaseHash->nLen = pBaseHash->nDense = pBaseHash->nScan = 0;
   hb_hashLiveFree( pBaseHash );
   /* sort order is rebuilt at the end */
   if( pBaseHash->pnOrder )
   {
      hb_xfree( pBaseHash->pnOrder );
      pBaseHash->pnOrder = NULL;
   }
   pBaseHash->nOrdered = 0;
   hb_hashIdxAlloc( pBaseHash );

   for( nPos = 0; nPos < pBaseHash->nUsed; ++nPos )
   {
      PHB_ITEM pKey = &pBaseHash->pPairs[ nPos ].key;
      HB_SIZE nFound = 0, nSlot = 0;

      if( ! HB_IS_HASHKEY( pKey ) )
      {
         /* not initialized pair or wrong key (e.g. from corrupted
            serialized data), items are released at the end because
            object destructors can access the hash */
         if( HB_IS_COMPLEX( pKey ) )
         {
            hb_itemRawMove( hb_stackAllocItem(), pKey );
            ++nRelease;
         }
         pKey->type = HB_IT_NIL;
         if( HB_IS_COMPLEX( &pBaseHash->pPairs[ nPos ].value ) )
         {
            hb_itemRawMove( hb_stackAllocItem(), &pBaseHash->pPairs[ nPos ].value );
            ++nRelease;
         }
         pBaseHash->pPairs[ nPos ].value.type = HB_IT_NIL;
         continue;
      }

      if( pBaseHash->pIndex )
      {
         HB_U32 uiHash = pBaseHash->pnHash[ nPos ] = hb_hashKeyHash( pKey );
         HB_SIZE nIdx;

         nSlot = ( HB_SIZE ) uiHash & pBaseHash->nMask;
         while( ( nIdx = hb_hashIdxGet( pBaseHash, nSlot ) ) != 0 )
         {
            if( pBaseHash->pnHash[ nIdx - 1 ] == uiHash &&
                hb_hashKeyEqual( &pBaseHash->pPairs[ nIdx - 1 ].key, pKey ) )
            {
               nFound = nIdx;
               break;
            }
            nSlot = ( nSlot + 1 ) & pBaseHash->nMask;
         }
      }
      else
      {
         HB_SIZE n;

         for( n = 0; n < nPos; ++n )
         {
            if( ! HB_HASH_ISHOLE( pBaseHash, n ) &&
                hb_hashKeyEqual( &pBaseHash->pPairs[ n ].key, pKey ) )
            {
               nFound = n + 1;
               break;
            }
         }
      }

      if( nFound )
      {
         /* duplicated key, keep the first key with the last value,
            the second key and the previous value are released at
            the end */
         hb_itemRawMove( hb_stackAllocItem(), pKey );
         hb_itemRawMove( hb_stackAllocItem(), &pBaseHash->pPairs[ nFound - 1 ].value );
         nRelease += 2;
         memcpy( &pBaseHash->pPairs[ nFound - 1 ].value,
                 &pBaseHash->pPairs[ nPos ].value, sizeof( HB_ITEM ) );
         pKey->type = HB_IT_NIL;
         pBaseHash->pPairs[ nPos ].value.type = HB_IT_NIL;
      }
      else
      {
         if( pBaseHash->pIndex )
            hb_hashIdxSet( pBaseHash, nSlot, nPos + 1 );
         pBaseHash->nLen++;
      }
   }

   hb_hashBinMakeDense( pBaseHash, pBaseHash->nLen );

   if( ( pBaseHash->iFlags & HB_HASH_KEEPORDER ) == 0 )
      hb_hashOrdBuild( pBaseHash );

   /* the hash is ready, now release removed items */
   while( nRelease-- )
      hb_stackPop();
}

/* merges sorted runs [nFrom, nMid) and [nMid, nEnd) of pair indexes */
static void hb_hashMergeRuns( PHB_HASHPAIR pPairs, int iFlags,
                              const HB_SIZE * pnSrc, HB_SIZE * pnDst,
                              HB_SIZE nFrom, HB_SIZE nMid, HB_SIZE nEnd )
{
   HB_SIZE nL = nFrom, nR = nMid, nO = nFrom;

   if( nMid >= nEnd || nMid == nFrom ||
       hb_hashItemCmp( &pPairs[ pnSrc[ nMid - 1 ] ].key,
                       &pPairs[ pnSrc[ nMid ] ].key, iFlags ) <= 0 )
   {
      memcpy( pnDst + nFrom, pnSrc + nFrom, ( nEnd - nFrom ) * sizeof( HB_SIZE ) );
      return;
   }
   while( nL < nMid && nR < nEnd )
   {
      if( hb_hashItemCmp( &pPairs[ pnSrc[ nR ] ].key,
                          &pPairs[ pnSrc[ nL ] ].key, iFlags ) < 0 )
         pnDst[ nO++ ] = pnSrc[ nR++ ];
      else
         pnDst[ nO++ ] = pnSrc[ nL++ ];
   }
   while( nL < nMid )
      pnDst[ nO++ ] = pnSrc[ nL++ ];
   while( nR < nEnd )
      pnDst[ nO++ ] = pnSrc[ nR++ ];
}

/* sorts array of pair indexes by keys, first nSorted indexes are already
 * sorted. The rest is sorted using merge sort and then merged with
 * the sorted part. It needs O(n) comparisons for sorted data.
 */
static void hb_hashSortIndexes( PHB_HASHPAIR pPairs, int iFlags,
                                HB_SIZE * pnIdx, HB_SIZE nLen, HB_SIZE nSorted )
{
   if( nSorted == 0 )
      nSorted = 1;
   while( nSorted < nLen &&
          hb_hashItemCmp( &pPairs[ pnIdx[ nSorted - 1 ] ].key,
                          &pPairs[ pnIdx[ nSorted ] ].key, iFlags ) <= 0 )
      ++nSorted;

   if( nSorted < nLen )
   {
      HB_SIZE * pnTmp = ( HB_SIZE * ) hb_xgrab( nLen * sizeof( HB_SIZE ) );
      HB_SIZE * pnSrc = pnIdx, * pnDst = pnTmp, * pnSwap;
      HB_SIZE nWidth, n;

      /* sort unsorted part */
      for( nWidth = 1; nWidth < nLen - nSorted; nWidth <<= 1 )
      {
         memcpy( pnDst, pnSrc, nSorted * sizeof( HB_SIZE ) );
         for( n = nSorted; n < nLen; n += nWidth << 1 )
         {
            HB_SIZE nMid = n + nWidth, nEnd;

            if( nMid > nLen )
               nMid = nLen;
            nEnd = nMid + nWidth;
            if( nEnd > nLen )
               nEnd = nLen;
            hb_hashMergeRuns( pPairs, iFlags, pnSrc, pnDst, n, nMid, nEnd );
         }
         pnSwap = pnSrc;
         pnSrc = pnDst;
         pnDst = pnSwap;
      }
      /* merge with sorted part */
      hb_hashMergeRuns( pPairs, iFlags, pnSrc, pnDst, 0, nSorted, nLen );
      if( pnDst != pnIdx )
         memcpy( pnIdx, pnDst, nLen * sizeof( HB_SIZE ) );
      hb_xfree( pnTmp );
   }
}

/* puts pairs into pair array in the order given by array of indexes,
 * hash cannot contain holes
 */
static void hb_hashBinPermute( PHB_BASEHASH pBaseHash, const HB_SIZE * pnIdx )
{
   HB_SIZE nLen = pBaseHash->nLen, n;
   PHB_HASHPAIR pNewPairs;

   for( n = 0; n < nLen; ++n )
   {
      if( pnIdx[ n ] != n )
         break;
   }
   if( n == nLen && pBaseHash->nUsed == nLen )
      return;

   pNewPairs = ( PHB_HASHPAIR ) hb_xgrab( pBaseHash->nSize * sizeof( HB_HASHPAIR ) );
   for( n = 0; n < nLen; ++n )
      memcpy( pNewPairs + n, pBaseHash->pPairs + pnIdx[ n ], sizeof( HB_HASHPAIR ) );
   for( ; n < pBaseHash->nSize; ++n )
   {
      pNewPairs[ n ].key.type = HB_IT_NIL;
      pNewPairs[ n ].value.type = HB_IT_NIL;
   }
   if( pBaseHash->pnHash )
   {
      HB_U32 * pnNewHash = ( HB_U32 * ) hb_xgrab( pBaseHash->nSize * sizeof( HB_U32 ) );

      for( n = 0; n < nLen; ++n )
         pnNewHash[ n ] = pBaseHash->pnHash[ pnIdx[ n ] ];
      hb_xfree( pBaseHash->pnHash );
      pBaseHash->pnHash = pnNewHash;
   }
   hb_xfree( pBaseHash->pPairs );
   pBaseHash->pPairs = pNewPairs;
   pBaseHash->nUsed = pBaseHash->nDense = pBaseHash->nScan = nLen;
   hb_hashLiveFree( pBaseHash );
   hb_hashIdxBuild( pBaseHash, HB_FALSE );
}

/* sorts pairs in pair array */
static void hb_hashBinSortPairs( PHB_BASEHASH pBaseHash )
{
   HB_SIZE nLen = pBaseHash->nLen;

   hb_hashBinMakeDense( pBaseHash, nLen );
   if( nLen > 1 )
   {
      HB_SIZE * pnIdx = ( HB_SIZE * ) hb_xgrab( nLen * sizeof( HB_SIZE ) ), n;

      for( n = 0; n < nLen; ++n )
         pnIdx[ n ] = n;
      hb_hashSortIndexes( pBaseHash->pPairs, pBaseHash->iFlags, pnIdx, nLen, 0 );
      hb_hashBinPermute( pBaseHash, pnIdx );
      hb_xfree( pnIdx );
   }
}

/* sort order of binary hashes without HB_HASH_KEEPORDER flag
 *
 * Pairs are not moved when keys are added, pnOrder keeps positions
 * of pairs in key order. It's updated when keys are added or deleted
 * so reading the hash never changes it. nOrdered is smaller then nLen
 * only when the order is being built.
 */

/* maximal number of not sorted keys inserted one by one */
#define HB_HASH_INSERT_MAX    8

/* creates sort order for existing pairs, they will be sorted later */
static void hb_hashOrdBuild( PHB_BASEHASH pBaseHash )
{
   HB_SIZE nPos, n = 0;

   if( pBaseHash->pnOrder == NULL && pBaseHash->nSize )
      pBaseHash->pnOrder = ( HB_SIZE * ) hb_xgrab( pBaseHash->nSize * sizeof( HB_SIZE ) );
   for( nPos = 0; nPos < pBaseHash->nUsed; ++nPos )
   {
      if( ! HB_HASH_ISHOLE( pBaseHash, nPos ) )
         pBaseHash->pnOrder[ n++ ] = nPos;
   }
   pBaseHash->nOrdered = 0;
   hb_hashOrdResolve( pBaseHash );
}

static void hb_hashOrdFree( PHB_BASEHASH pBaseHash )
{
   if( pBaseHash->pnOrder )
   {
      hb_xfree( pBaseHash->pnOrder );
      pBaseHash->pnOrder = NULL;
   }
   pBaseHash->nOrdered = 0;
}

/* returns position in sorted part of order where given key should be */
static HB_SIZE hb_hashOrdSearch( PHB_BASEHASH pBaseHash, PHB_ITEM pKey )
{
   HB_SIZE nLeft = 0, nRight = pBaseHash->nOrdered;

   while( nLeft < nRight )
   {
      HB_SIZE nMiddle = ( nLeft + nRight ) >> 1;

      if( hb_hashItemCmp( &pBaseHash->pPairs[ pBaseHash->pnOrder[ nMiddle ] ].key,
                          pKey, pBaseHash->iFlags ) < 0 )
         nLeft = nMiddle + 1;
      else
         nRight = nMiddle;
   }
   return nLeft;
}

/* sorts keys added after last sorting */
static void hb_hashOrdResolve( PHB_BASEHASH pBaseHash )
{
   HB_SIZE nLen = pBaseHash->nLen;

   if( pBaseHash->nOrdered < nLen )
   {
      HB_SIZE * pnOrder = pBaseHash->pnOrder;

      if( nLen - pBaseHash->nOrdered <= HB_HASH_INSERT_MAX )
      {
         while( pBaseHash->nOrdered < nLen )
         {
            HB_SIZE nNew = pnOrder[ pBaseHash->nOrdered ],
                    nAt = hb_hashOrdSearch( pBaseHash, &pBaseHash->pPairs[ nNew ].key );

            memmove( pnOrder + nAt + 1, pnOrder + nAt,
                     ( pBaseHash->nOrdered - nAt ) * sizeof( HB_SIZE ) );
            pnOrder[ nAt ] = nNew;
            pBaseHash->nOrdered++;
         }
      }
      else
      {
         hb_hashSortIndexes( pBaseHash->pPairs, pBaseHash->iFlags, pnOrder,
                             nLen, pBaseHash->nOrdered );
         pBaseHash->nOrdered = nLen;
      }
   }
}

/* returns index of the given pair in sort order */
static HB_SIZE hb_hashOrdRank( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_SIZE nIndex;

   nIndex = hb_hashOrdSearch( pBaseHash, &pBaseHash->pPairs[ nPos ].key );
   /* keys are unique so it's always the same pair */
   if( nIndex >= pBaseHash->nOrdered || pBaseHash->pnOrder[ nIndex ] != nPos )
   {
      for( nIndex = 0; nIndex < pBaseHash->nOrdered; ++nIndex )
      {
         if( pBaseHash->pnOrder[ nIndex ] == nPos )
            break;
      }
   }
   return nIndex;
}

/* adds new pair to sort order */
static void hb_hashOrdInsert( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_SIZE nAt = hb_hashOrdSearch( pBaseHash, &pBaseHash->pPairs[ nPos ].key );

   memmove( pBaseHash->pnOrder + nAt + 1, pBaseHash->pnOrder + nAt,
            ( pBaseHash->nOrdered - nAt ) * sizeof( HB_SIZE ) );
   pBaseHash->pnOrder[ nAt ] = nPos;
   pBaseHash->nOrdered++;
}

/* removes pair from sort order, it has to be called before the key
 * is cleared
 */
static void hb_hashOrdRemove( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_SIZE n = hb_hashOrdSearch( pBaseHash, &pBaseHash->pPairs[ nPos ].key );

   /* protection against inconsistent comparison results */
   if( n >= pBaseHash->nOrdered || pBaseHash->pnOrder[ n ] != nPos )
   {
      for( n = 0; n < pBaseHash->nOrdered; ++n )
      {
         if( pBaseHash->pnOrder[ n ] == nPos )
            break;
      }
      if( n == pBaseHash->nOrdered )
         return;
   }
   pBaseHash->nOrdered--;
   memmove( pBaseHash->pnOrder + n, pBaseHash->pnOrder + n + 1,
            ( pBaseHash->nOrdered - n ) * sizeof( HB_SIZE ) );
}

/* removes holes from pair array */
static void hb_hashBinCompact( PHB_BASEHASH pBaseHash )
{
   if( pBaseHash->pnOrder && pBaseHash->nUsed != pBaseHash->nLen )
   {
      HB_SIZE * pnMap = ( HB_SIZE * ) hb_xgrab( pBaseHash->nUsed * sizeof( HB_SIZE ) );
      HB_SIZE nFrom, nTo = 0;

      for( nFrom = 0; nFrom < pBaseHash->nUsed; ++nFrom )
      {
         if( ! HB_HASH_ISHOLE( pBaseHash, nFrom ) )
         {
            if( nTo != nFrom )
            {
               memcpy( pBaseHash->pPairs + nTo, pBaseHash->pPairs + nFrom, sizeof( HB_HASHPAIR ) );
               pBaseHash->pPairs[ nFrom ].key.type = HB_IT_NIL;
               pBaseHash->pPairs[ nFrom ].value.type = HB_IT_NIL;
               if( pBaseHash->pnHash )
                  pBaseHash->pnHash[ nTo ] = pBaseHash->pnHash[ nFrom ];
            }
            pnMap[ nFrom ] = nTo++;
         }
      }
      for( nFrom = 0; nFrom < pBaseHash->nLen; ++nFrom )
         pBaseHash->pnOrder[ nFrom ] = pnMap[ pBaseHash->pnOrder[ nFrom ] ];
      hb_xfree( pnMap );
      pBaseHash->nUsed = pBaseHash->nDense = pBaseHash->nScan = nTo;
      hb_hashLiveFree( pBaseHash );
      hb_hashIdxBuild( pBaseHash, HB_FALSE );
   }
   else
      hb_hashBinMakeDense( pBaseHash, pBaseHash->nLen );
}

/* prepares binary hash for access, it changes the hash only when keys
 * were changed (HB_HASH_RESORT) like the sorted array did
 */
static void hb_hashBinPrepare( PHB_BASEHASH pBaseHash )
{
   if( pBaseHash->iFlags & HB_HASH_RESORT )
      hb_hashBinRehash( pBaseHash );
}

/* puts pairs in pair array in iteration order without holes */
static void hb_hashBinDense( PHB_BASEHASH pBaseHash )
{
   hb_hashBinPrepare( pBaseHash );
   if( pBaseHash->pnOrder )
   {
      HB_SIZE n;

      hb_hashBinPermute( pBaseHash, pBaseHash->pnOrder );
      for( n = 0; n < pBaseHash->nLen; ++n )
         pBaseHash->pnOrder[ n ] = n;
   }
   else
      hb_hashBinMakeDense( pBaseHash, pBaseHash->nLen );
}

/* returns position in pair array of the pair with given index (0 based),
 * it does not change the hash (except HB_HASH_RESORT) so many threads
 * can read the same hash
 */
static HB_SIZE hb_hashBinPos( PHB_BASEHASH pBaseHash, HB_SIZE nIndex )
{
   hb_hashBinPrepare( pBaseHash );
   if( pBaseHash->pnOrder )
      return pBaseHash->pnOrder[ nIndex ];
   if( nIndex >= pBaseHash->nDense && pBaseHash->nUsed != pBaseHash->nLen )
      return hb_hashLiveFind( pBaseHash, nIndex );
   return nIndex;
}

/* returns index (0 based) of the pair at given position in pair array */
static HB_SIZE hb_hashBinRank( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   if( pBaseHash->pnOrder )
      return hb_hashOrdRank( pBaseHash, nPos );
   return hb_hashLiveRank( pBaseHash, nPos );
}

/* returns position of pair + 1 or 0 if key does not exist,
 * when puiHash is not NULL then for not found key it receives hash value
 * and pnSlot free index slot or HB_HASH_NOSLOT for hashes without index
 */
static HB_SIZE hb_hashBinFind( PHB_BASEHASH pBaseHash, PHB_ITEM pKey,
                               HB_U32 * puiHash, HB_SIZE * pnSlot )
{
   if( pBaseHash->iFlags & HB_HASH_RESORT )
      hb_hashBinRehash( pBaseHash );

   if( pBaseHash->pIndex == NULL )
   {
      HB_SIZE nPos;

      for( nPos = 0; nPos < pBaseHash->nUsed; ++nPos )
      {
         if( ! HB_HASH_ISHOLE( pBaseHash, nPos ) &&
             hb_hashKeyEqual( &pBaseHash->pPairs[ nPos ].key, pKey ) )
            return nPos + 1;
      }
      if( puiHash )
      {
         *puiHash = 0;
         *pnSlot = HB_HASH_NOSLOT;
      }
   }
   else
   {
      HB_U32 uiHash = hb_hashKeyHash( pKey );
      HB_SIZE nSlot = ( HB_SIZE ) uiHash & pBaseHash->nMask, nIdx;

      while( ( nIdx = hb_hashIdxGet( pBaseHash, nSlot ) ) != 0 )
      {
         if( pBaseHash->pnHash[ nIdx - 1 ] == uiHash &&
             hb_hashKeyEqual( &pBaseHash->pPairs[ nIdx - 1 ].key, pKey ) )
            return nIdx;
         nSlot = ( nSlot + 1 ) & pBaseHash->nMask;
      }
      if( puiHash )
      {
         *puiHash = uiHash;
         *pnSlot = nSlot;
      }
   }
   return 0;
}

/* adds new key which does not exist in the hash, returns its position,
 * nSlot equal to HB_HASH_NOSLOT means that uiHash is not calculated
 */
static HB_SIZE hb_hashBinAdd( PHB_BASEHASH pBaseHash, PHB_ITEM pKey,
                              HB_U32 uiHash, HB_SIZE nSlot )
{
   HB_BOOL fHash = nSlot != HB_HASH_NOSLOT;
   HB_SIZE nPos;

   if( pBaseHash->nUsed == pBaseHash->nSize )
   {
      hb_hashBinGrow( pBaseHash );
      nSlot = HB_HASH_NOSLOT;
   }

   nPos = pBaseHash->nUsed++;
   pBaseHash->nLen++;
   if( pBaseHash->nDense == nPos && pBaseHash->nScan == nPos )
      pBaseHash->nDense = pBaseHash->nScan = pBaseHash->nUsed;
   if( pBaseHash->pnLive )
      hb_hashLiveUpdate( pBaseHash, nPos, HB_TRUE );

   if( pBaseHash->pIndex )
   {
      if( ! fHash )
         uiHash = hb_hashKeyHash( pKey );
      if( nSlot == HB_HASH_NOSLOT )
         nSlot = hb_hashIdxFree( pBaseHash, uiHash );
      pBaseHash->pnHash[ nPos ] = uiHash;
      hb_hashIdxSet( pBaseHash, nSlot, nPos + 1 );
   }
   hb_itemCopy( &pBaseHash->pPairs[ nPos ].key, pKey );
   if( pBaseHash->pnOrder )
      hb_hashOrdInsert( pBaseHash, nPos );

   return nPos;
}

/* deletes pair at given position of pair array */
static void hb_hashBinDel( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_HASHPAIR pair;

   if( ( pBaseHash->iFlags & HB_HASH_RESORT ) == 0 )
   {
      if( pBaseHash->pnOrder )
         hb_hashOrdRemove( pBaseHash, nPos );
      if( pBaseHash->pIndex )
         hb_hashIdxRemove( pBaseHash, nPos );
      if( pBaseHash->pnLive )
         hb_hashLiveUpdate( pBaseHash, nPos, HB_FALSE );
   }

   memcpy( &pair, pBaseHash->pPairs + nPos, sizeof( HB_HASHPAIR ) );
   pBaseHash->pPairs[ nPos ].key.type = HB_IT_NIL;
   pBaseHash->pPairs[ nPos ].value.type = HB_IT_NIL;

   if( --pBaseHash->nLen == 0 )
      hb_hashFreeArrays( pBaseHash );
   else if( ( pBaseHash->iFlags & HB_HASH_RESORT ) == 0 )
   {
      if( nPos < pBaseHash->nDense )
      {
         if( nPos == pBaseHash->nDense - 1 )
            pBaseHash->nDense--;
         else
         {
            pBaseHash->nDense = nPos;
            pBaseHash->nScan = nPos + 1;
         }
      }
      /* remove holes from the end */
      while( pBaseHash->nUsed > pBaseHash->nDense &&
             HB_HASH_ISHOLE( pBaseHash, pBaseHash->nUsed - 1 ) )
         pBaseHash->nUsed--;
      if( pBaseHash->nScan > pBaseHash->nUsed )
         pBaseHash->nScan = pBaseHash->nUsed;
      /* positions of pairs after holes are translated by Fenwick tree,
         it's created here so reading the hash does not change it */
      if( pBaseHash->nUsed == pBaseHash->nLen )
         hb_hashLiveFree( pBaseHash );
      else if( pBaseHash->pnLive == NULL && pBaseHash->pnOrder == NULL )
         hb_hashLiveBuild( pBaseHash );
   }

   hb_hashPairClear( &pair );
}

/* releases unused memory after deleting pairs */
static void hb_hashBinShrink( PHB_BASEHASH pBaseHash )
{
   if( ( pBaseHash->iFlags & HB_HASH_RESORT ) == 0 )
   {
      if( pBaseHash->nSize > ( HB_HASH_LINEAR_MAX << 1 ) &&
          pBaseHash->nLen < ( pBaseHash->nSize >> 2 ) )
      {
         HB_SIZE nNewSize = pBaseHash->nLen << 1;

         if( nNewSize < HB_HASH_LINEAR_MAX )
            nNewSize = HB_HASH_LINEAR_MAX;
         hb_hashBinCompact( pBaseHash );
         hb_hashBinResize( pBaseHash, nNewSize );
      }
      else if( pBaseHash->nUsed - pBaseHash->nLen > pBaseHash->nLen &&
               pBaseHash->nUsed - pBaseHash->nLen > HB_HASH_LINEAR_MAX )
         /* more holes then pairs */
         hb_hashBinCompact( pBaseHash );
   }
}

/* non binary hashes, sorted array */

static void hb_hashResort( PHB_BASEHASH pBaseHash )
{
   HB_SIZE nPos;
   PHB_HASHPAIR pPairs = ( PHB_HASHPAIR )
                           hb_xgrab( pBaseHash->nLen * sizeof( HB_HASHPAIR ) );
   for( nPos = 0; nPos < pBaseHash->nLen; ++nPos )
   {
      memcpy( pPairs + nPos, pBaseHash->pPairs + pBaseHash->pnPos[ nPos ], sizeof( HB_HASHPAIR ) );
      pBaseHash->pnPos[ nPos ] = nPos;
   }

   hb_xfree( pBaseHash->pPairs );
   pBaseHash->pPairs = pPairs;
   pBaseHash->nSize = pBaseHash->nLen;
   pBaseHash->pnPos = ( HB_SIZE * )
         hb_xrealloc( pBaseHash->pnPos, pBaseHash->nSize * sizeof( HB_SIZE ) );
}

static void hb_hashSortDo( PHB_BASEHASH pBaseHash )
{
   HB_SIZE nFrom;
   int iFlags = pBaseHash->iFlags;

   if( pBaseHash->pnPos )
   {
      HB_SIZE * pnPos = pBaseHash->pnPos;

      pnPos[ 0 ] = 0;
      for( nFrom = 1; nFrom < pBaseHash->nLen; ++nFrom )
      {
         PHB_ITEM pKey = &pBaseHash->pPairs[ nFrom ].key;
         HB_SIZE nLeft = 0, nRight = nFrom;

         while( nLeft < nRight )
         {
            HB_SIZE nMiddle = ( nLeft + nRight ) >> 1;
            int i = hb_hashItemCmp( &pBaseHash->pPairs[ pnPos[ nMiddle ] ].key,
                                    pKey, iFlags );
            if( i > 0 )
               nRight = nMiddle;
            else
               nLeft = nMiddle + 1;
         }
         if( nLeft < nFrom )
         {
            nRight = nFrom;
            do
               pnPos[ nRight ] = pnPos[ nRight - 1 ];
            while( --nRight > nLeft );
         }
         pnPos[ nLeft ] = nFrom;
      }
   }
   else
   {
      /* The hash array is probably quite well sorted so this trivial
       * algorithm is the most efficient one [druzus]
       */

      for( nFrom = 1; nFrom < pBaseHash->nLen; ++nFrom )
      {
         HB_SIZE nPos = nFrom;
         while( nPos > 0 && hb_hashItemCmp( &pBaseHash->pPairs[ nPos - 1 ].key,
                                            &pBaseHash->pPairs[ nPos ].key,
                                            iFlags ) > 0 )
         {
            HB_HASHPAIR pair;
            memcpy( &pair, pBaseHash->pPairs + nPos - 1, sizeof( HB_HASHPAIR ) );
            memcpy( pBaseHash->pPairs + nPos - 1, pBaseHash->pPairs + nPos, sizeof( HB_HASHPAIR ) );
            memcpy( pBaseHash->pPairs + nPos, &pair, sizeof( HB_HASHPAIR ) );
            --nPos;
         }
      }
   }

   pBaseHash->iFlags &= ~HB_HASH_RESORT;
}

/* returns HB_TRUE and position of pair in pair array when key is found,
 * otherwise position in sort order where the key should be inserted
 */
static HB_BOOL hb_hashSortFind( PHB_BASEHASH pBaseHash, PHB_ITEM pKey, HB_SIZE * pnPos )
{
   HB_SIZE nLeft, nRight;
   int iFlags = pBaseHash->iFlags;

   if( iFlags & HB_HASH_RESORT )
      hb_hashSortDo( pBaseHash );

   nLeft = 0;
   nRight = pBaseHash->nLen;

   while( nLeft < nRight )
   {
      HB_SIZE nMiddle = ( nLeft + nRight ) >> 1;
      int i = hb_hashItemCmp( &pBaseHash->pPairs[ pBaseHash->pnPos ?
                                  pBaseHash->pnPos[ nMiddle ] : nMiddle ].key,
                              pKey, iFlags );
      if( i == 0 )
      {
         *pnPos = pBaseHash->pnPos ? pBaseHash->pnPos[ nMiddle ] : nMiddle;
         return HB_TRUE;
      }
      else if( i < 0 )
         nLeft = nMiddle + 1;
      else
         nRight = nMiddle;
   }

   *pnPos = nLeft;
   return HB_FALSE;
}

static void hb_hashSortResize( PHB_BASEHASH pBaseHash, HB_SIZE nNewSize )
{
   if( pBaseHash->nSize < nNewSize )
   {
      if( pBaseHash->nSize )
      {
         pBaseHash->pPairs = ( PHB_HASHPAIR ) hb_xrealloc( pBaseHash->pPairs,
                                          nNewSize * sizeof( HB_HASHPAIR ) );
         if( pBaseHash->pnPos )
            pBaseHash->pnPos = ( HB_SIZE * ) hb_xrealloc( pBaseHash->pnPos,
                                             nNewSize * sizeof( HB_SIZE ) );
      }
      else
      {
         pBaseHash->pPairs = ( PHB_HASHPAIR ) hb_xgrab( nNewSize * sizeof( HB_HASHPAIR ) );
         if( pBaseHash->iFlags & HB_HASH_KEEPORDER )
            pBaseHash->pnPos = ( HB_SIZE * ) hb_xgrab( nNewSize * sizeof( HB_SIZE ) );
      }

      do
      {
         pBaseHash->pPairs[ pBaseHash->nSize ].key.type = HB_IT_NIL;
         pBaseHash->pPairs[ pBaseHash->nSize ].value.type = HB_IT_NIL;
      }
      while( ++pBaseHash->nSize < nNewSize );
   }
   else if( pBaseHash->nSize > nNewSize && pBaseHash->nLen <= nNewSize )
   {
      pBaseHash->nSize = nNewSize;
      if( nNewSize )
      {
         pBaseHash->pPairs = ( PHB_HASHPAIR ) hb_xrealloc( pBaseHash->pPairs,
                                          nNewSize * sizeof( HB_HASHPAIR ) );
         if( pBaseHash->pnPos )
            pBaseHash->pnPos = ( HB_SIZE * ) hb_xrealloc( pBaseHash->pnPos,
                                             nNewSize * sizeof( HB_SIZE ) );
      }
      else
         hb_hashFreeArrays( pBaseHash );
   }
}

/* inserts new pair at the position returned by hb_hashSortFind() */
static HB_SIZE hb_hashSortAdd( PHB_BASEHASH pBaseHash, PHB_ITEM pKey, HB_SIZE nPos )
{
   if( pBaseHash->nSize == pBaseHash->nLen )
      hb_hashSortResize( pBaseHash, pBaseHash->nSize < HB_HASH_ALLOC_MIN ?
                         HB_HASH_ALLOC_MIN : pBaseHash->nSize + ( pBaseHash->nSize >> 1 ) );

   if( pBaseHash->pnPos )
   {
      memmove( pBaseHash->pnPos + nPos + 1, pBaseHash->pnPos + nPos,
               ( pBaseHash->nLen - nPos ) * sizeof( HB_SIZE ) );
      nPos = ( pBaseHash->pnPos[ nPos ] = pBaseHash->nLen );
   }
   else if( nPos < pBaseHash->nLen )
   {
      memmove( pBaseHash->pPairs + nPos + 1, pBaseHash->pPairs + nPos,
               ( pBaseHash->nLen - nPos ) * sizeof( HB_HASHPAIR ) );
      pBaseHash->pPairs[ nPos ].key.type = HB_IT_NIL;
      pBaseHash->pPairs[ nPos ].value.type = HB_IT_NIL;
   }

   pBaseHash->nUsed = ++pBaseHash->nLen;
   hb_itemCopy( &pBaseHash->pPairs[ nPos ].key, pKey );

   return nPos;
}

static void hb_hashSortDel( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   HB_HASHPAIR pair;

   memcpy( &pair, pBaseHash->pPairs + nPos, sizeof( HB_HASHPAIR ) );

   if( --pBaseHash->nLen == 0 )
   {
      pBaseHash->pPairs[ nPos ].key.type = HB_IT_NIL;
      pBaseHash->pPairs[ nPos ].value.type = HB_IT_NIL;
      hb_hashFreeArrays( pBaseHash );
   }
   else
   {
      if( pBaseHash->pnPos && ( pBaseHash->iFlags & HB_HASH_RESORT ) == 0 )
      {
         HB_SIZE n = 0;
         while( n < pBaseHash->nLen )
         {
            if( pBaseHash->pnPos[ n ] > nPos )
               pBaseHash->pnPos[ n++ ]--;
            else if( pBaseHash->pnPos[ n ] == nPos )
               memmove( &pBaseHash->pnPos[ n ], &pBaseHash->pnPos[ n + 1 ],
                        ( pBaseHash->nLen - n ) * sizeof( HB_SIZE ) );
            else
               ++n;
         }
      }

      if( nPos != pBaseHash->nLen )
         memmove( pBaseHash->pPairs + nPos, pBaseHash->pPairs + nPos + 1,
                  ( pBaseHash->nLen - nPos ) * sizeof( HB_HASHPAIR ) );

      pBaseHash->pPairs[ pBaseHash->nLen ].key.type = HB_IT_NIL;
      pBaseHash->pPairs[ pBaseHash->nLen ].value.type = HB_IT_NIL;
      pBaseHash->nUsed = pBaseHash->nLen;

      if( pBaseHash->nSize > ( HB_HASH_LINEAR_MAX << 1 ) &&
          pBaseHash->nLen < ( pBaseHash->nSize >> 2 ) )
         hb_hashSortResize( pBaseHash, pBaseHash->nLen << 1 );
   }

   hb_hashPairClear( &pair );
}

/* common functions */

/* returns position of key in pair array + 1 or 0 if not found */
static HB_SIZE hb_hashFindPos( PHB_BASEHASH pBaseHash, PHB_ITEM pKey )
{
   if( HB_HASH_ISBINARY( pBaseHash ) )
      return hb_hashBinFind( pBaseHash, pKey, NULL, NULL );
   else
   {
      HB_SIZE nPos;
      return hb_hashSortFind( pBaseHash, pKey, &nPos ) ? nPos + 1 : 0;
   }
}

/* returns position of key in iteration order + 1 or 0 if not found */
static HB_SIZE hb_hashFindIndex( PHB_BASEHASH pBaseHash, PHB_ITEM pKey )
{
   if( HB_HASH_ISBINARY( pBaseHash ) )
   {
      HB_SIZE nPos;

      hb_hashBinPrepare( pBaseHash );
      nPos = hb_hashBinFind( pBaseHash, pKey, NULL, NULL );
      return nPos ? hb_hashBinRank( pBaseHash, nPos - 1 ) + 1 : 0;
   }
   else
   {
      HB_SIZE nPos;
      return hb_hashSortFind( pBaseHash, pKey, &nPos ) ? nPos + 1 : 0;
   }
}

static PHB_ITEM hb_hashValuePtr( PHB_BASEHASH pBaseHash, PHB_ITEM pKey, HB_BOOL fAdd )
{
   HB_SIZE nPos;

   if( HB_HASH_ISBINARY( pBaseHash ) )
   {
      HB_U32 uiHash;
      HB_SIZE nSlot;

      nPos = hb_hashBinFind( pBaseHash, pKey, &uiHash, &nSlot );
      if( nPos )
         return &pBaseHash->pPairs[ nPos - 1 ].value;
      if( ! fAdd )
         return NULL;
      nPos = hb_hashBinAdd( pBaseHash, pKey, uiHash, nSlot );
   }
   else
   {
      if( hb_hashSortFind( pBaseHash, pKey, &nPos ) )
         return &pBaseHash->pPairs[ nPos ].value;
      if( ! fAdd )
         return NULL;
      nPos = hb_hashSortAdd( pBaseHash, pKey, nPos );
   }

   if( pBaseHash->pDefault )
      hb_itemCloneTo( &pBaseHash->pPairs[ nPos ].value, pBaseHash->pDefault );

   return &pBaseHash->pPairs[ nPos ].value;
}

static HB_BOOL hb_hashNewValue( PHB_BASEHASH pBaseHash, PHB_ITEM pKey, PHB_ITEM pValue )
{
   HB_SIZE nPos;

   if( HB_HASH_ISBINARY( pBaseHash ) )
   {
      HB_U32 uiHash;
      HB_SIZE nSlot;

      if( hb_hashBinFind( pBaseHash, pKey, &uiHash, &nSlot ) )
         return HB_FALSE;
      nPos = hb_hashBinAdd( pBaseHash, pKey, uiHash, nSlot );
   }
   else
   {
      if( hb_hashSortFind( pBaseHash, pKey, &nPos ) )
         return HB_FALSE;
      nPos = hb_hashSortAdd( pBaseHash, pKey, nPos );
   }

   hb_itemCopyFromRef( &pBaseHash->pPairs[ nPos ].value, pValue );

   return HB_TRUE;
}

static void hb_hashNewPair( PHB_BASEHASH pBaseHash, PHB_ITEM * pKeyPtr, PHB_ITEM * pValPtr )
{
   if( HB_HASH_ISBINARY( pBaseHash ) )
   {
      if( pBaseHash->nUsed == pBaseHash->nSize )
         hb_hashBinGrow( pBaseHash );
   }
   else if( pBaseHash->nSize == pBaseHash->nLen )
      hb_hashSortResize( pBaseHash, pBaseHash->nSize < HB_HASH_ALLOC_MIN ?
                         HB_HASH_ALLOC_MIN : pBaseHash->nSize + ( pBaseHash->nSize >> 1 ) );

   if( pBaseHash->pnPos )
      pBaseHash->pnPos[ pBaseHash->nLen ] = pBaseHash->nLen;

   *pKeyPtr = &pBaseHash->pPairs[ pBaseHash->nUsed ].key;
   *pValPtr = &pBaseHash->pPairs[ pBaseHash->nUsed ].value;

   pBaseHash->nUsed++;
   pBaseHash->nLen++;

   /* the key will be set by caller so sort order and index have to be
      rebuilt before next access */
   pBaseHash->iFlags |= HB_HASH_RESORT;
}

/* deletes pair at given position in pair array */
static void hb_hashDelPair( PHB_BASEHASH pBaseHash, HB_SIZE nPos )
{
   if( HB_HASH_ISBINARY( pBaseHash ) )
      hb_hashBinDel( pBaseHash, nPos );
   else
      hb_hashSortDel( pBaseHash, nPos );
}

/* changes hash flags and converts internal structures when necessary */
static void hb_hashFlagsChange( PHB_BASEHASH pBaseHash, int iNewFlags )
{
   int iOldFlags = pBaseHash->iFlags;

   /* pending reindexing cannot be cleared by user */
   iNewFlags |= iOldFlags & HB_HASH_RESORT;

   if( ( iOldFlags & HB_HASH_BINARY ) && ( iNewFlags & HB_HASH_BINARY ) )
   {
      if( ( iOldFlags & HB_HASH_KEEPORDER ) == 0 && ( iNewFlags & HB_HASH_KEEPORDER ) != 0 )
      {
         /* keep current order as insertion order */
         hb_hashBinDense( pBaseHash );
         hb_hashOrdFree( pBaseHash );
      }
      pBaseHash->iFlags = iNewFlags;
      if( ( iOldFlags & HB_HASH_KEEPORDER ) != 0 && ( iNewFlags & HB_HASH_KEEPORDER ) == 0 &&
          ( iNewFlags & HB_HASH_RESORT ) == 0 )
      {
         hb_hashLiveFree( pBaseHash );
         hb_hashOrdBuild( pBaseHash );
      }
   }
   else if( iOldFlags & HB_HASH_BINARY )
   {
      /* binary hash -> sorted array */
      hb_hashBinDense( pBaseHash );
      hb_hashOrdFree( pBaseHash );
      hb_hashLiveFree( pBaseHash );
      if( pBaseHash->pIndex )
      {
         hb_xfree( pBaseHash->pIndex );
         pBaseHash->pIndex = NULL;
         pBaseHash->nMask = 0;
      }
      if( pBaseHash->pnHash )
      {
         hb_xfree( pBaseHash->pnHash );
         pBaseHash->pnHash = NULL;
      }
      /* new comparison rules */
      pBaseHash->iFlags = iNewFlags | HB_HASH_RESORT;
      if( ( iNewFlags & HB_HASH_KEEPORDER ) && pBaseHash->nSize )
         pBaseHash->pnPos = ( HB_SIZE * ) hb_xgrab( pBaseHash->nSize * sizeof( HB_SIZE ) );
   }
   else if( iNewFlags & HB_HASH_BINARY )
   {
      /* sorted array -> binary hash, the current order of pairs is
         insertion order or key order which will be fixed later */
      if( pBaseHash->pnPos )
      {
         hb_xfree( pBaseHash->pnPos );
         pBaseHash->pnPos = NULL;
      }
      pBaseHash->nUsed = pBaseHash->nLen;
      pBaseHash->iFlags = iNewFlags | HB_HASH_RESORT;
   }
   else
   {
      pBaseHash->iFlags = iNewFlags;
      if( ( iOldFlags & HB_HASH_KEEPORDER ) == 0 && ( iNewFlags & HB_HASH_KEEPORDER ) != 0 &&
          pBaseHash->pnPos == NULL && pBaseHash->nSize )
      {
         HB_SIZE n = pBaseHash->nSize;

         pBaseHash->pnPos = ( HB_SIZE * ) hb_xgrab( n * sizeof( HB_SIZE ) );
         do
         {
            --n;
            pBaseHash->pnPos[ n ] = n;
         }
         while( n );
      }
      else if( ( iNewFlags & HB_HASH_KEEPORDER ) == 0 && pBaseHash->pnPos != NULL )
      {
         /* pnPos is not valid when resorting is pending, then pairs
            are sorted later */
         if( pBaseHash->nLen && ( iNewFlags & HB_HASH_RESORT ) == 0 )
            hb_hashResort( pBaseHash );
         hb_xfree( pBaseHash->pnPos );
         pBaseHash->pnPos = NULL;
      }
   }
}

PHB_ITEM hb_hashNew( PHB_ITEM pItem )
{
   PHB_BASEHASH pBaseHash;

   HB_TRACE( HB_TR_DEBUG, ( "hb_hashNew(%p)", ( void * ) pItem ) );

   if( pItem == NULL )
      pItem = hb_itemNew( NULL );
   else if( HB_IS_COMPLEX( pItem ) )
      hb_itemClear( pItem );

   pBaseHash = ( PHB_BASEHASH ) hb_gcAllocRaw( sizeof( HB_BASEHASH ), &s_gcHashFuncs );
   pBaseHash->pPairs    = NULL;
   pBaseHash->pDefault  = NULL;
   pBaseHash->pnPos     = NULL;
   pBaseHash->pnHash    = NULL;
   pBaseHash->pIndex    = NULL;
   pBaseHash->pnLive    = NULL;
   pBaseHash->pnOrder   = NULL;
   pBaseHash->nOrdered  = 0;
   pBaseHash->nSize     = 0;
   pBaseHash->nLen      = 0;
   pBaseHash->nUsed     = 0;
   pBaseHash->nDense    = 0;
   pBaseHash->nScan     = 0;
   pBaseHash->nMask     = 0;
   pBaseHash->iIdxWidth = 0;
   pBaseHash->iFlags    = HB_HASH_FLAG_DEFAULT;

   pItem->type = HB_IT_HASH;
   pItem->item.asHash.value = pBaseHash;

   return pItem;
}

HB_SIZE hb_hashLen( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashLen(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;

      /* rehashing may remove duplicated keys */
      if( HB_HASH_ISBINARY( pBaseHash ) && ( pBaseHash->iFlags & HB_HASH_RESORT ) )
         hb_hashBinRehash( pBaseHash );
      return pBaseHash->nLen;
   }
   else
      return 0;
}

void hb_hashPreallocate( PHB_ITEM pHash, HB_SIZE nNewSize )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashPreallocate(%p,%" HB_PFS "u)", ( void * ) pHash, nNewSize ) );

   if( HB_IS_HASH( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;

      if( HB_HASH_ISBINARY( pBaseHash ) )
      {
         if( nNewSize > pBaseHash->nSize ||
             ( nNewSize < pBaseHash->nSize && nNewSize >= pBaseHash->nLen ) )
            hb_hashBinResize( pBaseHash, nNewSize );
      }
      else
         hb_hashSortResize( pBaseHash, nNewSize );
   }
}

HB_BOOL hb_hashAllocNewPair( PHB_ITEM pHash, PHB_ITEM * pKeyPtr, PHB_ITEM * pValPtr )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashAllocNewPair(%p,%p,%p)", ( void * ) pHash, ( void * ) pKeyPtr, ( void * ) pValPtr ) );

   if( HB_IS_HASH( pHash ) )
   {
      hb_hashNewPair( pHash->item.asHash.value, pKeyPtr, pValPtr );
      return HB_TRUE;
   }
   else
      return HB_FALSE;
}

void hb_hashSort( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashSort(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;

      if( HB_HASH_ISBINARY( pBaseHash ) )
      {
         hb_hashBinDense( pBaseHash );
         if( pBaseHash->iFlags & HB_HASH_KEEPORDER )
            hb_hashBinSortPairs( pBaseHash );
      }
      else
      {
         if( pBaseHash->iFlags & HB_HASH_RESORT )
            hb_hashSortDo( pBaseHash );

         if( pBaseHash->pnPos && pBaseHash->nLen )
            hb_hashResort( pBaseHash );
      }
   }
}

PHB_ITEM hb_hashGetItemPtr( PHB_ITEM pHash, PHB_ITEM pKey, int iFlags )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetItemPtr(%p,%p,%d)", ( void * ) pHash, ( void * ) pKey, iFlags ) );

   if( HB_IS_HASH( pHash ) && HB_IS_HASHKEY( pKey ) )
   {
      PHB_ITEM pDest = hb_hashValuePtr( pHash->item.asHash.value, pKey,
         iFlags && ( pHash->item.asHash.value->iFlags & iFlags ) == iFlags );
      if( pDest )
         return HB_IS_BYREF( pDest ) ? hb_itemUnRef( pDest ) : pDest;
   }

   return NULL;
}

PHB_ITEM hb_hashGetCItemPtr( PHB_ITEM pHash, const char * pszKey )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetCItemPtr(%p,%s)", ( void * ) pHash, pszKey ) );

   if( HB_IS_HASH( pHash ) )
   {
      HB_STACK_TLS_PRELOAD
      /* we will not make any copy of pKey (autoadd is disabled) so it's
       * safe to use hb_itemPutCConst()
       */
      PHB_ITEM pKey = hb_itemPutCConst( hb_stackAllocItem(), pszKey );
      PHB_ITEM pDest = hb_hashValuePtr( pHash->item.asHash.value, pKey, HB_FALSE );
      hb_stackPop();
      if( pDest )
         return HB_IS_BYREF( pDest ) ? hb_itemUnRef( pDest ) : pDest;
   }

   return NULL;
}

HB_SIZE hb_hashGetCItemPos( PHB_ITEM pHash, const char * pszKey )
{
   HB_SIZE nPos = 0;

   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetCItemPos(%p,%s)", ( void * ) pHash, pszKey ) );

   if( HB_IS_HASH( pHash ) )
   {
      HB_STACK_TLS_PRELOAD
      /* we will not make any copy of pKey (autoadd is disabled) so it's
       * safe to use hb_itemPutCConst()
       */
      PHB_ITEM pKey = hb_itemPutCConst( hb_stackAllocItem(), pszKey );

      nPos = hb_hashFindIndex( pHash->item.asHash.value, pKey );
      hb_stackPop();
   }

   return nPos;
}

PHB_ITEM hb_hashGetItemRefPtr( PHB_ITEM pHash, PHB_ITEM pKey )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetItemRefPtr(%p,%p)", ( void * ) pHash, ( void * ) pKey ) );

   if( HB_IS_HASH( pHash ) && HB_IS_HASHKEY( pKey ) )
   {
      PHB_ITEM pDest = hb_hashValuePtr( pHash->item.asHash.value, pKey,
            ( pHash->item.asHash.value->iFlags & HB_HASH_AUTOADD_REFERENCE ) ==
            HB_HASH_AUTOADD_REFERENCE );
      if( pDest )
      {
         if( ! HB_IS_BYREF( pDest ) )
            pDest = hb_memvarDetachLocal( pDest );
         return pDest;
      }
   }

   return NULL;
}

HB_BOOL hb_hashScan( PHB_ITEM pHash, PHB_ITEM pKey, HB_SIZE * pnPos )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashScan(%p,%p,%p)", ( void * ) pHash, ( void * ) pKey, ( void * ) pnPos ) );

   if( HB_IS_HASH( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;
      HB_SIZE nPos;

      if( HB_IS_HASHKEY( pKey ) )
      {
         nPos = pnPos ? hb_hashFindIndex( pBaseHash, pKey ) :
                        hb_hashFindPos( pBaseHash, pKey );
         if( nPos )
         {
            if( pnPos )
               *pnPos = nPos;
            return HB_TRUE;
         }
      }
      else if( HB_IS_HASH( pKey ) && hb_hashLen( pKey ) == 1 )
      {
         PHB_ITEM pKey2 = hb_hashGetKeyAt( pKey, 1 );
         PHB_ITEM pVal2 = hb_hashGetValueAt( pKey, 1 );

         nPos = pKey2 && pVal2 ? hb_hashFindPos( pBaseHash, pKey2 ) : 0;
         if( nPos )
         {
            PHB_ITEM pVal1 = &pBaseHash->pPairs[ nPos - 1 ].value;

            if( HB_IS_BYREF( pVal1 ) )
               pVal1 = hb_itemUnRef( pVal1 );
            if( hb_itemEqual( pVal1, pVal2 ) )
            {
               if( pnPos )
                  *pnPos = HB_HASH_ISBINARY( pBaseHash ) ?
                           hb_hashFindIndex( pBaseHash, pKey2 ) : nPos;
               return HB_TRUE;
            }
         }
      }
   }
   if( pnPos )
      *pnPos = 0;
   return HB_FALSE;
}

/* when the key is not found pnPos receives the position of the greatest
 * key smaller than the given one or 0 if there is no such key
 */
HB_BOOL hb_hashScanSoft( PHB_ITEM pHash, PHB_ITEM pKey, HB_SIZE * pnPos )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashScanSoft(%p,%p,%p)", ( void * ) pHash, ( void * ) pKey, ( void * ) pnPos ) );

   if( HB_IS_HASH( pHash ) && HB_IS_HASHKEY( pKey ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;
      HB_SIZE nPos;

      if( HB_HASH_ISBINARY( pBaseHash ) )
      {
         if( pnPos )
            hb_hashBinPrepare( pBaseHash );
         nPos = hb_hashBinFind( pBaseHash, pKey, NULL, NULL );
         if( nPos )
         {
            if( pnPos )
               *pnPos = hb_hashBinRank( pBaseHash, nPos - 1 ) + 1;
            return HB_TRUE;
         }
         if( pnPos )
         {
            int iFlags = pBaseHash->iFlags;

            if( iFlags & HB_HASH_KEEPORDER )
            {
               HB_SIZE n;

               for( n = 0; n < pBaseHash->nUsed; ++n )
               {
                  PHB_ITEM pPairKey = &pBaseHash->pPairs[ n ].key;

                  if( ! HB_IS_NIL( pPairKey ) &&
                      hb_hashItemCmp( pPairKey, pKey, iFlags ) < 0 &&
                      ( nPos == 0 ||
                        hb_hashItemCmp( pPairKey, &pBaseHash->pPairs[ nPos - 1 ].key,
                                        iFlags ) > 0 ) )
                     nPos = n + 1;
               }
               if( nPos )
                  nPos = hb_hashBinRank( pBaseHash, nPos - 1 ) + 1;
            }
            else
            {
               HB_SIZE nRight = pBaseHash->nLen;

               /* binary search in sorted pairs */
               while( nPos < nRight )
               {
                  HB_SIZE nMiddle = ( nPos + nRight ) >> 1;

                  if( hb_hashItemCmp( &pBaseHash->pPairs[ hb_hashBinPos( pBaseHash, nMiddle ) ].key,
                                      pKey, iFlags ) < 0 )
                     nPos = nMiddle + 1;
                  else
                     nRight = nMiddle;
               }
            }
            *pnPos = nPos;
         }
         return HB_FALSE;
      }
      else if( hb_hashSortFind( pBaseHash, pKey, &nPos ) )
      {
         if( pnPos )
            *pnPos = nPos + 1;
         return HB_TRUE;
      }
      else
      {
         if( pnPos )
         {
            if( nPos != 0 && pBaseHash->pnPos )
               nPos = pBaseHash->pnPos[ nPos - 1 ] + 1;
            *pnPos = nPos;
         }
         return HB_FALSE;
      }
   }
   if( pnPos )
      *pnPos = 0;
   return HB_FALSE;
}

HB_BOOL hb_hashClear( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashClear(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;

      if( pBaseHash->nSize )
      {
         while( pBaseHash->nUsed )
         {
            PHB_ITEM pKey, pVal;

            pBaseHash->nUsed--;
            pKey = &pBaseHash->pPairs[ pBaseHash->nUsed ].key;
            pVal = &pBaseHash->pPairs[ pBaseHash->nUsed ].value;
            if( HB_IS_NIL( pKey ) && HB_IS_NIL( pVal ) )
               continue;
            if( pBaseHash->nLen )
               pBaseHash->nLen--;
            /* destructors may access the hash */
            pBaseHash->iFlags |= HB_HASH_RESORT;
            if( HB_IS_COMPLEX( pKey ) )
               hb_itemClear( pKey );
            if( HB_IS_COMPLEX( pVal ) )
               hb_itemClear( pVal );
         }
         pBaseHash->nLen = 0;
         /*
          * This condition is a protection against recursive call
          * from .prg object destructor [druzus]
          */
         if( pBaseHash->nSize )
            hb_hashFreeArrays( pBaseHash );
         pBaseHash->iFlags &= ~HB_HASH_RESORT;
      }
      return HB_TRUE;
   }

   return HB_FALSE;
}

HB_BOOL hb_hashDel( PHB_ITEM pHash, PHB_ITEM pKey )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashDel(%p,%p)", ( void * ) pHash, ( void * ) pKey ) );

   if( HB_IS_HASH( pHash ) && HB_IS_HASHKEY( pKey ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;
      HB_SIZE nPos = hb_hashFindPos( pBaseHash, pKey );

      if( nPos )
      {
         hb_hashDelPair( pBaseHash, nPos - 1 );
         if( HB_HASH_ISBINARY( pBaseHash ) )
            hb_hashBinShrink( pBaseHash );
         return HB_TRUE;
      }
   }

   return HB_FALSE;
}

HB_BOOL hb_hashRemove( PHB_ITEM pHash, PHB_ITEM pItem )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashRemove(%p,%p)", ( void * ) pHash, ( void * ) pItem ) );

   if( HB_IS_HASH( pHash ) )
   {
      if( HB_IS_HASHKEY( pItem ) )
      {
         hb_hashDel( pHash, pItem );
         return HB_TRUE;
      }
      else if( HB_IS_ARRAY( pItem ) )
      {
         HB_SIZE n = 0;
         PHB_ITEM pKey;
         while( ( pKey = hb_arrayGetItemPtr( pItem, ++n ) ) != NULL )
            hb_hashDel( pHash, pKey );
         return HB_TRUE;
      }
      else if( HB_IS_HASH( pItem ) )
      {
         if( pHash->item.asHash.value == pItem->item.asHash.value )
            hb_hashClear( pHash );
         else
         {
            HB_SIZE nPos = 0;
            PHB_ITEM pKey;
            while( ( pKey = hb_hashGetKeyAt( pItem, ++nPos ) ) != NULL )
               hb_hashDel( pHash, pKey );
         }
         return HB_TRUE;
      }
   }
   return HB_FALSE;
}

HB_BOOL hb_hashAdd( PHB_ITEM pHash, PHB_ITEM pKey, PHB_ITEM pValue )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashAdd(%p,%p,%p)", ( void * ) pHash, ( void * ) pKey, ( void * ) pValue ) );

   if( HB_IS_HASH( pHash ) && HB_IS_HASHKEY( pKey ) )
   {
      PHB_ITEM pDest = hb_hashValuePtr( pHash->item.asHash.value, pKey, HB_TRUE );
      if( pDest )
      {
         if( HB_IS_BYREF( pDest ) )
            pDest = hb_itemUnRef( pDest );
         if( pValue )
            hb_itemCopyFromRef( pDest, pValue );
         else
            hb_itemSetNil( pDest );
         return HB_TRUE;
      }
   }

   return HB_FALSE;
}

HB_BOOL hb_hashAddNew( PHB_ITEM pHash, PHB_ITEM pKey, PHB_ITEM pValue )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashAddNew(%p,%p,%p)", ( void * ) pHash, ( void * ) pKey, ( void * ) pValue ) );

   if( HB_IS_HASH( pHash ) && HB_IS_HASHKEY( pKey ) )
      return hb_hashNewValue( pHash->item.asHash.value, pKey, pValue );
   else
      return HB_FALSE;
}

PHB_ITEM hb_hashGetKeyAt( PHB_ITEM pHash, HB_SIZE nPos )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetKeyAt(%p,%" HB_PFS "u)", ( void * ) pHash, nPos ) );

   if( HB_IS_HASH( pHash ) && nPos > 0 && nPos <= hb_hashLen( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;

      if( HB_HASH_ISBINARY( pBaseHash ) )
      {
         nPos = hb_hashBinPos( pBaseHash, nPos - 1 ) + 1;
         /* rehashing may remove duplicated keys */
         if( nPos > pBaseHash->nUsed )
            return NULL;
      }
      return &pBaseHash->pPairs[ nPos - 1 ].key;
   }
   return NULL;
}

PHB_ITEM hb_hashGetValueAt( PHB_ITEM pHash, HB_SIZE nPos )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetValueAt(%p,%" HB_PFS "u)", ( void * ) pHash, nPos ) );

   if( HB_IS_HASH( pHash ) && nPos > 0 && nPos <= hb_hashLen( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;
      PHB_ITEM pValue;

      if( HB_HASH_ISBINARY( pBaseHash ) )
      {
         nPos = hb_hashBinPos( pBaseHash, nPos - 1 ) + 1;
         if( nPos > pBaseHash->nUsed )
            return NULL;
      }
      pValue = &pBaseHash->pPairs[ nPos - 1 ].value;
      return HB_IS_BYREF( pValue ) ? hb_itemUnRef( pValue ) : pValue;
   }
   return NULL;
}

HB_BOOL hb_hashDelAt( PHB_ITEM pHash, HB_SIZE nPos )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashDelAt(%p,%" HB_PFS "u)", ( void * ) pHash, nPos ) );

   if( HB_IS_HASH( pHash ) && nPos > 0 && nPos <= hb_hashLen( pHash ) )
   {
      PHB_BASEHASH pBaseHash = pHash->item.asHash.value;

      if( HB_HASH_ISBINARY( pBaseHash ) )
      {
         nPos = hb_hashBinPos( pBaseHash, nPos - 1 ) + 1;
         if( nPos > pBaseHash->nUsed )
            return HB_FALSE;
         hb_hashBinDel( pBaseHash, nPos - 1 );
         hb_hashBinShrink( pBaseHash );
      }
      else
         hb_hashSortDel( pBaseHash, nPos - 1 );
      return HB_TRUE;
   }
   return HB_FALSE;
}

/* retrieves the hash unique ID */
void * hb_hashId( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashId(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
      return ( void * ) pHash->item.asHash.value;
   else
      return NULL;
}

/* retrieves numer of references to the hash */
HB_COUNTER hb_hashRefs( PHB_ITEM pHash )
{
   if( HB_IS_HASH( pHash ) )
      return hb_gcRefCount( pHash->item.asHash.value );
   else
      return 0;
}

/* creates new hash in pDest, its pairs are copied later by
 * hb_hashCloneFill() called from hb_nestedCloneDefer() loop, so deeply
 * nested hashes and arrays are cloned without recursion
 */
void hb_hashCloneBody( PHB_ITEM pDest, PHB_ITEM pHash, PHB_NESTED_CLONED pClonedList )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashCloneBody(%p,%p,%p)", ( void * ) pDest, ( void * ) pHash, ( void * ) pClonedList ) );

   hb_hashNew( pDest );
   hb_nestedCloneDefer( pClonedList, pDest, pHash );
}

/* copies pairs to the empty hash created by hb_hashCloneBody() */
void hb_hashCloneFill( PHB_ITEM pDest, PHB_ITEM pHash, PHB_NESTED_CLONED pClonedList )
{
   PHB_BASEHASH pSrcBase, pDstBase;
   HB_SIZE nPos;

   HB_TRACE( HB_TR_DEBUG, ( "hb_hashCloneFill(%p,%p,%p)", ( void * ) pDest, ( void * ) pHash, ( void * ) pClonedList ) );

   pSrcBase = pHash->item.asHash.value;
   if( HB_HASH_ISBINARY( pSrcBase ) )
      hb_hashBinPrepare( pSrcBase );
   else if( pSrcBase->iFlags & HB_HASH_RESORT )
      hb_hashSortDo( pSrcBase );

   pDstBase = pDest->item.asHash.value;
   pDstBase->iFlags = pSrcBase->iFlags;
   if( pSrcBase->pDefault )
   {
      pDstBase->pDefault = hb_itemNew( pSrcBase->pDefault );
      hb_gcUnlock( pDstBase->pDefault );
   }

   if( HB_HASH_ISBINARY( pSrcBase ) )
   {
      /* copy of internal structures, the source hash is not changed */
      HB_SIZE nSize = pSrcBase->nSize;

      if( nSize )
      {
         pDstBase->pPairs = ( PHB_HASHPAIR ) hb_xgrab( nSize * sizeof( HB_HASHPAIR ) );
         for( nPos = 0; nPos < nSize; ++nPos )
         {
            pDstBase->pPairs[ nPos ].key.type = HB_IT_NIL;
            pDstBase->pPairs[ nPos ].value.type = HB_IT_NIL;
         }
         if( pSrcBase->pnHash )
         {
            pDstBase->pnHash = ( HB_U32 * ) hb_xgrab( nSize * sizeof( HB_U32 ) );
            memcpy( pDstBase->pnHash, pSrcBase->pnHash, pSrcBase->nUsed * sizeof( HB_U32 ) );
         }
         if( pSrcBase->pIndex )
         {
            HB_SIZE nBytes = ( pSrcBase->nMask + 1 ) * ( HB_SIZE ) pSrcBase->iIdxWidth;

            pDstBase->pIndex = hb_xgrab( nBytes );
            memcpy( pDstBase->pIndex, pSrcBase->pIndex, nBytes );
            pDstBase->nMask = pSrcBase->nMask;
            pDstBase->iIdxWidth = pSrcBase->iIdxWidth;
         }
         if( pSrcBase->pnLive )
         {
            pDstBase->pnLive = ( HB_SIZE * ) hb_xgrab( ( nSize + 1 ) * sizeof( HB_SIZE ) );
            memcpy( pDstBase->pnLive, pSrcBase->pnLive, ( nSize + 1 ) * sizeof( HB_SIZE ) );
         }
         if( pSrcBase->pnOrder )
         {
            pDstBase->pnOrder = ( HB_SIZE * ) hb_xgrab( nSize * sizeof( HB_SIZE ) );
            memcpy( pDstBase->pnOrder, pSrcBase->pnOrder, pSrcBase->nLen * sizeof( HB_SIZE ) );
            pDstBase->nOrdered = pSrcBase->nOrdered;
         }
         pDstBase->nSize = nSize;
         pDstBase->nDense = pSrcBase->nDense;
         pDstBase->nScan = pSrcBase->nScan;
      }
      for( nPos = 0; nPos < pSrcBase->nUsed; ++nPos )
      {
         PHB_ITEM pValue = &pSrcBase->pPairs[ nPos ].value;

         pDstBase->nUsed = nPos + 1;
         if( HB_HASH_ISHOLE( pSrcBase, nPos ) )
            continue;
         if( HB_IS_BYREF( pValue ) )
            pValue = hb_itemUnRef( pValue );
         hb_itemCopy( &pDstBase->pPairs[ nPos ].key, &pSrcBase->pPairs[ nPos ].key );
         pDstBase->nLen++;
         hb_nestedCloneDo( &pDstBase->pPairs[ nPos ].value, pValue, pClonedList );
      }
   }
   else
   {
      hb_hashSortResize( pDstBase, pSrcBase->nLen );
      if( pSrcBase->pnPos && pSrcBase->nLen )
         memcpy( pDstBase->pnPos, pSrcBase->pnPos, pSrcBase->nLen * sizeof( HB_SIZE ) );
      for( nPos = 0; nPos < pSrcBase->nLen; ++nPos )
      {
         PHB_ITEM pValue = &pSrcBase->pPairs[ nPos ].value;
         if( HB_IS_BYREF( pValue ) )
            pValue = hb_itemUnRef( pValue );
         hb_itemCopy( &pDstBase->pPairs[ nPos ].key, &pSrcBase->pPairs[ nPos ].key );
         pDstBase->nUsed = ++pDstBase->nLen;
         hb_nestedCloneDo( &pDstBase->pPairs[ nPos ].value, pValue, pClonedList );
      }
   }
}

PHB_ITEM hb_hashCloneTo( PHB_ITEM pDest, PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashCloneTo(%p,%p)", ( void * ) pDest, ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
   {
      HB_NESTED_CLONED clonedList;

      hb_nestedCloneInit( &clonedList, ( void * ) pHash->item.asHash.value, pDest );
      hb_hashCloneBody( pDest, pHash, &clonedList );
      hb_nestedCloneFree( &clonedList );
   }

   return pDest;
}

PHB_ITEM hb_hashClone( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashClone(%p)", ( void * ) pHash ) );

   return hb_hashCloneTo( hb_itemNew( NULL ), pHash );
}

void hb_hashJoin( PHB_ITEM pDest, PHB_ITEM pSource, int iType )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashJoin(%p,%p,%d)", ( void * ) pDest, ( void * ) pSource, iType ) );

   if( HB_IS_HASH( pDest ) && HB_IS_HASH( pSource ) )
   {
      PHB_BASEHASH pBaseHash;
      PHB_ITEM pKey;
      HB_SIZE nPos;

      switch( iType )
      {
         case HB_HASH_UNION:        /* OR */
            if( pSource->item.asHash.value != pDest->item.asHash.value )
            {
               nPos = 0;
               while( ( pKey = hb_hashGetKeyAt( pSource, ++nPos ) ) != NULL )
                  hb_hashAdd( pDest, pKey, hb_hashGetValueAt( pSource, nPos ) );
            }
            break;

         case HB_HASH_INTERSECT:    /* AND */
            pBaseHash = pDest->item.asHash.value;
            if( pBaseHash != pSource->item.asHash.value )
            {
               HB_BOOL fBinary = HB_HASH_ISBINARY( pBaseHash );

               if( fBinary && ( pBaseHash->iFlags & HB_HASH_RESORT ) )
                  hb_hashBinRehash( pBaseHash );
               for( nPos = 0; nPos < pBaseHash->nUsed; )
               {
                  PHB_ITEM pSrcVal;

                  if( fBinary && HB_HASH_ISHOLE( pBaseHash, nPos ) )
                  {
                     ++nPos;
                     continue;
                  }
                  pSrcVal = hb_hashValuePtr( pSource->item.asHash.value,
                                             &pBaseHash->pPairs[ nPos ].key, HB_FALSE );
                  if( pSrcVal )
                  {
                     PHB_ITEM pDestVal = &pBaseHash->pPairs[ nPos ].value;
                     if( HB_IS_BYREF( pDestVal ) )
                        pDestVal = hb_itemUnRef( pDestVal );
                     hb_itemCopyFromRef( pDestVal, pSrcVal );
                     ++nPos;
                  }
                  else
                  {
                     hb_hashDelPair( pBaseHash, nPos );
                     /* holes do not move pairs in binary hashes */
                     if( fBinary )
                        ++nPos;
                  }
               }
               if( fBinary )
                  hb_hashBinShrink( pBaseHash );
            }
            break;

         case HB_HASH_DIFFERENCE:   /* XOR */
            if( pSource->item.asHash.value == pDest->item.asHash.value )
               hb_hashClear( pDest );
            else
            {
               nPos = 0;
               while( ( pKey = hb_hashGetKeyAt( pSource, ++nPos ) ) != NULL )
               {
                  if( ! hb_hashDel( pDest, pKey ) )
                     hb_hashAdd( pDest, pKey, hb_hashGetValueAt( pSource, nPos ) );
               }
            }
            break;

         case HB_HASH_REMOVE:       /* NOT -> h1 AND ( h1 XOR h2 ) */
            if( pSource->item.asHash.value == pDest->item.asHash.value )
               hb_hashClear( pDest );
            else
            {
               nPos = 0;
               while( ( pKey = hb_hashGetKeyAt( pSource, ++nPos ) ) != NULL )
                  hb_hashDel( pDest, pKey );
            }
            break;
      }
   }
}

PHB_ITEM hb_hashGetKeys( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetKeys(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
   {
      PHB_ITEM pKeys, pKey;
      HB_SIZE nPos = 0;

      pKeys = hb_itemArrayNew( hb_hashLen( pHash ) );
      while( ( pKey = hb_hashGetKeyAt( pHash, ++nPos ) ) != NULL )
      {
         PHB_ITEM pDest = hb_arrayGetItemPtr( pKeys, nPos );
         if( ! pDest )
            break;
         hb_itemCopy( pDest, pKey );
      }
      return pKeys;
   }

   return NULL;
}

PHB_ITEM hb_hashGetValues( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetValues(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
   {
      PHB_ITEM pValues, pVal;
      HB_SIZE nPos = 0;

      pValues = hb_itemArrayNew( hb_hashLen( pHash ) );
      while( ( pVal = hb_hashGetValueAt( pHash, ++nPos ) ) != NULL )
      {
         PHB_ITEM pDest = hb_arrayGetItemPtr( pValues, nPos );
         if( ! pDest )
            break;
         hb_itemCopy( pDest, pVal );
      }
      return pValues;
   }

   return NULL;
}

void hb_hashSetDefault( PHB_ITEM pHash, PHB_ITEM pValue )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashSetDefault(%p,%p)", ( void * ) pHash, ( void * ) pValue ) );

   if( HB_IS_HASH( pHash ) )
   {
      if( pHash->item.asHash.value->pDefault )
      {
         hb_itemRelease( pHash->item.asHash.value->pDefault );
         pHash->item.asHash.value->pDefault = NULL;
      }
      if( pValue && ! HB_IS_NIL( pValue ) &&
          ( ! HB_IS_HASH( pValue ) || pHash->item.asHash.value !=
                                     pValue->item.asHash.value ) )
      {
         pHash->item.asHash.value->pDefault = hb_itemClone( pValue );
         hb_gcUnlock( pHash->item.asHash.value->pDefault );
      }
   }
}

PHB_ITEM hb_hashGetDefault( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetDefault(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
      return pHash->item.asHash.value->pDefault;
   else
      return NULL;
}

void hb_hashSetFlags( PHB_ITEM pHash, int iFlags )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashSetFlags(%p,%d)", ( void * ) pHash, iFlags ) );

   if( HB_IS_HASH( pHash ) )
      hb_hashFlagsChange( pHash->item.asHash.value,
                          pHash->item.asHash.value->iFlags | iFlags );
}

void hb_hashClearFlags( PHB_ITEM pHash, int iFlags )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashClearFlags(%p,%d)", ( void * ) pHash, iFlags ) );

   if( HB_IS_HASH( pHash ) )
      hb_hashFlagsChange( pHash->item.asHash.value,
                          pHash->item.asHash.value->iFlags & ~iFlags );
}

int hb_hashGetFlags( PHB_ITEM pHash )
{
   HB_TRACE( HB_TR_DEBUG, ( "hb_hashGetFlags(%p)", ( void * ) pHash ) );

   if( HB_IS_HASH( pHash ) )
      return pHash->item.asHash.value->iFlags;
   else
      return 0;
}
