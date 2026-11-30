/*
 * Item serialization code
 *
 * Copyright 2007 Przemyslaw Czerpak <druzus / at / priv.onet.pl>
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

#include "hbapi.h"
#include "hbapiitm.h"
#include "hbapicls.h"
#include "hbapicdp.h"
#include "hbapierr.h"
#include "hbzlib.h"
#include "hbvm.h"
#include "hbstack.h"
#include "hbserial.ch"


/*
HB_UCHAR [ 1 ] - item type
   0. NIL               0
   1. TRUE              0
   2. FALSE             0
   3. ZERO              0
   4. INT8              1
   5. INT16             2
   6. INT24             3
   7. INT32             4
   8. INT64             8
   9. DOUBLE IEEE754 LE 8
  10. DATE              3
  11. STRING8           1+n
  12. STRING16          2+n
  13. STRING32          4+n
  14. ARRAY8            1+n
  15. ARRAY16           2+n
  16. ARRAY32           4+n
  17. ARRAYREF8         1+n
  18. ARRAYREF16        2+n
  19. ARRAYREF32        4+n
  20. HASH8             1+n
  21. HASH16            2+n
  22. HASH32            4+n
  23. HASHREF8          1+n
  24. HASHREF16         2+n
  25. HASHREF32         4+n
  26. SYMBOL            1+n
  27. CYCLIC REFERENCE  4
  28. OBJECT MARKER     n+1+m+1
  29. STRNUL            0
  30. STRPAD8           1+1+n
  31. STRPAD16          2+2+n
  32. STRPAD32          4+4+n
  33. INT8NUM           1+1
  34. INT16NUM          2+2
  35. INT24NUM          3+1
  36. INT32NUM          4+1
  37. INT64NUM          8+1
  38. DBLNUM            8+1+1
  39. TIMESTAMP         8
  40. HASHFLAGS         2
  41. HASHDEFAULT VALUE 0
  42. ZCOMPRESS         4+4+n

xHarbour types HB_SERIAL_XHB_*:
  67. 'C' <BE64:n><str> 8+n
  76. 'L' 'T'|'F'       1
  78. 'N' 'I'<BE64>     1+8
  78. 'N' 'L'<BE64>     1+8
  78. 'N' 'X'<BE64>     1+8
  78. 'N' 'D'<IEEE754LE>1+8
  68. 'D' <BE64>        8
  84. 'T' <IEEE754LE>   8
  90. 'Z'               0
complex ones:
  65. 'A' <BE64>        8+n   <val>,...
  66. 'B'               1+n   <val>       (HB_SaveBlock())
  72. 'H' <BE64>        8+n   <key,val>,...
  79. 'O' <BE64>        8+n   <clsname>,<msg,val>,...   (__ClsGetPropertiesAndValues())
  81. 'Q' <BE64:n>      8+n   <clsname>,HBPersistent:SaveToText(raw)
  82. 'R' 'A' <BE64>    1+8   (index to array of arrays)
  82. 'R' 'O' <BE64>    1+8   (index to array of objects)
  82. 'R' 'H' <BE64>    1+8   (index to array of hashes)
  82. 'R' 'B' <BE64>    1+8   (index to array of codeblock)
*/

#define HB_SERIAL_NIL         0
#define HB_SERIAL_TRUE        1
#define HB_SERIAL_FALSE       2
#define HB_SERIAL_ZERO        3
#define HB_SERIAL_INT8        4
#define HB_SERIAL_INT16       5
#define HB_SERIAL_INT24       6
#define HB_SERIAL_INT32       7
#define HB_SERIAL_INT64       8
#define HB_SERIAL_DOUBLE      9
#define HB_SERIAL_DATE       10
#define HB_SERIAL_STRING8    11
#define HB_SERIAL_STRING16   12
#define HB_SERIAL_STRING32   13
#define HB_SERIAL_ARRAY8     14
#define HB_SERIAL_ARRAY16    15
#define HB_SERIAL_ARRAY32    16
#define HB_SERIAL_ARRAYREF8  17
#define HB_SERIAL_ARRAYREF16 18
#define HB_SERIAL_ARRAYREF32 19
#define HB_SERIAL_HASH8      20
#define HB_SERIAL_HASH16     21
#define HB_SERIAL_HASH32     22
#define HB_SERIAL_HASHREF8   23
#define HB_SERIAL_HASHREF16  24
#define HB_SERIAL_HASHREF32  25
#define HB_SERIAL_SYMBOL     26
#define HB_SERIAL_REF        27
#define HB_SERIAL_OBJ        28
#define HB_SERIAL_STRNUL     29
#define HB_SERIAL_STRPAD8    30
#define HB_SERIAL_STRPAD16   31
#define HB_SERIAL_STRPAD32   32
#define HB_SERIAL_INT8NUM    33
#define HB_SERIAL_INT16NUM   34
#define HB_SERIAL_INT24NUM   35
#define HB_SERIAL_INT32NUM   36
#define HB_SERIAL_INT64NUM   37
#define HB_SERIAL_DBLNUM     38
#define HB_SERIAL_TIMESTAMP  39
#define HB_SERIAL_HASHFLAGS  40
#define HB_SERIAL_HASHDEFVAL 41
#define HB_SERIAL_ZCOMPRESS  42
/* xHarbour types */
#define HB_SERIAL_XHB_A      65
#define HB_SERIAL_XHB_B      66
#define HB_SERIAL_XHB_C      67
#define HB_SERIAL_XHB_D      68
#define HB_SERIAL_XHB_H      72
#define HB_SERIAL_XHB_L      76
#define HB_SERIAL_XHB_O      79
#define HB_SERIAL_XHB_Q      81
#define HB_SERIAL_XHB_R      82
#define HB_SERIAL_XHB_N      78
#define HB_SERIAL_XHB_T      84
#define HB_SERIAL_XHB_Z      90


#define HB_SERIAL_DUMMYOFFSET ( ( HB_SIZE ) -1 )

#define HB_SERIAL_REFLSTINIT  16

/* 64-bit big endian sizes and integer numbers used in xHarbour format
 * and little endian 64-bit integers. Without 64-bit integer type sizes
 * are taken from low 32 bits (HB_SIZE is 32-bit) and numbers which do not
 * fit in HB_MAXINT are stored as doubles, converting such doubles to
 * integer types is undefined in C. */
#if defined( HB_I64_MAX )
#  define HB_SER_GET_BE_SIZE( p )   ( ( HB_SIZE ) HB_GET_BE_UINT64( p ) )
#  define HB_SER_GET_BE_INT( p )    ( ( int ) HB_GET_BE_UINT64( p ) )
#  define HB_SER_GET_BE_LONG( p )   ( ( long ) HB_GET_BE_UINT64( p ) )
#  define HB_SER_PUT_BE_INT64( i, p ) \
            hb_itemPutNInt( i, ( HB_MAXINT ) HB_GET_BE_UINT64( p ) )
#  define HB_SER_PUT_LE_INT64( i, p ) \
            hb_itemPutNInt( i, HB_GET_LE_INT64( p ) )
#  define HB_SER_PUT_LE_INT64LEN( i, p, n ) \
            hb_itemPutNIntLen( i, HB_GET_LE_INT64( p ), n )
#else
#  define HB_SER_GET_BE_SIZE( p )   ( ( HB_SIZE ) HB_GET_BE_UINT32( ( const HB_BYTE * ) ( p ) + 4 ) )
#  define HB_SER_GET_BE_INT( p )    ( ( int ) ( HB_I32 ) HB_GET_BE_UINT32( ( const HB_BYTE * ) ( p ) + 4 ) )
#  define HB_SER_GET_BE_LONG( p )   ( ( long ) ( HB_I32 ) HB_GET_BE_UINT32( ( const HB_BYTE * ) ( p ) + 4 ) )
#  define HB_SER_PUT_BE_INT64( i, p ) \
            hb_serPutInt64( i, ( double ) ( HB_I32 ) HB_GET_BE_UINT32( p ) * 4294967296.0 + \
                               ( double ) HB_GET_BE_UINT32( ( const HB_BYTE * ) ( p ) + 4 ), -1 )
#  define HB_SER_PUT_LE_INT64( i, p ) \
            hb_serPutInt64( i, HB_GET_LE_INT64( p ), -1 )
#  define HB_SER_PUT_LE_INT64LEN( i, p, n ) \
            hb_serPutInt64( i, HB_GET_LE_INT64( p ), n )

/* iWidth < 0 means that the width is not given */
static void hb_serPutInt64( PHB_ITEM pItem, double dValue, int iWidth )
{
   if( HB_DBL_LIM_LONG( dValue ) )
   {
      if( iWidth >= 0 )
         hb_itemPutNIntLen( pItem, ( HB_MAXINT ) dValue, iWidth );
      else
         hb_itemPutNInt( pItem, ( HB_MAXINT ) dValue );
   }
   else
      hb_itemPutNDLen( pItem, dValue, iWidth, 0 );
}
#endif

typedef struct
{
   void *   value;
   HB_SIZE  nOffset;
   int      iRefs;
   int      iType;
} HB_REF_ITEM, * PHB_REF_ITEM;

typedef struct
{
   HB_SIZE        nSize;
   HB_SIZE        nCount;
   PHB_REF_ITEM   pRefs;
} HB_REF_LIST, * PHB_REF_LIST;

static HB_SIZE hb_deserializeItem( PHB_ITEM pItem,
                                   PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                                   const HB_UCHAR * pBuffer, HB_SIZE nOffset,
                                   PHB_REF_LIST pRefList );

#if 0
static void hb_itemSerialRefListShow( PHB_REF_LIST pRefList )
{
   HB_SIZE nPos;

   printf( "\n================================\n" );
   printf( "pRefList->nSize=%ld, pRefList->nCount=%ld\n", pRefList->nSize, pRefList->nCount );

   for( nPos = 0; nPos < pRefList->nCount; ++nPos )
   {
      printf( "\t%ld] value=0x%p, nOffset=%ld, iRefs=%d, iType=%d\n", nPos,
              pRefList->pRefs[ nPos ].value,
              pRefList->pRefs[ nPos ].nOffset,
              pRefList->pRefs[ nPos ].iRefs,
              pRefList->pRefs[ nPos ].iType );
   }
   printf( "================================\n" ); fflush( stdout );
}
#endif

static void hb_itemSerialRefListInit( PHB_REF_LIST pRefList )
{
   memset( pRefList, 0, sizeof( HB_REF_LIST ) );
}

static void hb_itemSerialRefListFree( PHB_REF_LIST pRefList )
{
   if( pRefList->nSize )
      hb_xfree( pRefList->pRefs );
}

static PHB_REF_ITEM hb_itemSerialValueFind( PHB_REF_LIST pRefList, void * value,
                                            HB_SIZE * pnPos )
{
   HB_SIZE nFirst, nLast, nMiddle;

   nFirst = 0;
   nLast = pRefList->nCount;
   nMiddle = ( nFirst + nLast ) >> 1;

   while( nFirst < nLast )
   {
      if( ( HB_PTRUINT ) pRefList->pRefs[ nMiddle ].value < ( HB_PTRUINT ) value )
         nFirst = nMiddle + 1;
      else if( ( HB_PTRUINT ) pRefList->pRefs[ nMiddle ].value > ( HB_PTRUINT ) value )
         nLast = nMiddle;
      else
      {
         * pnPos = nMiddle;
         return &pRefList->pRefs[ nMiddle ];
      }
      nMiddle = ( nFirst + nLast ) >> 1;
   }

   * pnPos = nMiddle;

   return NULL;
}

static PHB_REF_ITEM hb_itemSerialOffsetFind( PHB_REF_LIST pRefList, HB_SIZE nOffset,
                                             int iType, HB_SIZE * pnPos )
{
   HB_SIZE nFirst, nLast, nMiddle;

   nFirst = 0;
   nLast = pRefList->nCount;
   nMiddle = ( nFirst + nLast ) >> 1;

   while( nFirst < nLast )
   {
      if( pRefList->pRefs[ nMiddle ].nOffset < nOffset )
         nFirst = nMiddle + 1;
      else if( pRefList->pRefs[ nMiddle ].nOffset > nOffset )
         nLast = nMiddle;
      else if( pRefList->pRefs[ nMiddle ].iType < iType )
         nFirst = nMiddle + 1;
      else if( pRefList->pRefs[ nMiddle ].iType > iType )
         nLast = nMiddle;
      else
      {
         * pnPos = nMiddle;
         return &pRefList->pRefs[ nMiddle ];
      }
      nMiddle = ( nFirst + nLast ) >> 1;
   }

   * pnPos = nMiddle;

   return NULL;
}

static PHB_REF_ITEM hb_itemSerialRefNew( PHB_REF_LIST pRefList, HB_SIZE nPos )
{
   PHB_REF_ITEM pRef;
   HB_SIZE nMove;

   if( pRefList->nCount >= pRefList->nSize )
   {
      if( pRefList->nSize == 0 )
         pRefList->nSize = HB_SERIAL_REFLSTINIT;
      else
         pRefList->nSize += pRefList->nSize >> 1;
      pRefList->pRefs = ( PHB_REF_ITEM )
                        hb_xrealloc( pRefList->pRefs,
                                     pRefList->nSize * sizeof( HB_REF_ITEM ) );
   }

   nMove = pRefList->nCount - nPos;
   pRef = &pRefList->pRefs[ pRefList->nCount++ ];
   while( nMove-- > 0 )
   {
      *pRef = *( pRef - 1 );
      pRef--;
   }

   return pRef;
}

/* used by hb_itemSerialSize() for HB_IT_ARRAY and HB_IT_HASH */
static HB_BOOL hb_itemSerialValueRef( PHB_REF_LIST pRefList, void * value,
                                      HB_SIZE nOffset )
{
   PHB_REF_ITEM pRef;
   HB_SIZE nPos;

   if( ( pRef = hb_itemSerialValueFind( pRefList, value, &nPos ) ) != NULL )
   {
      pRef->iRefs = 1;
      return HB_TRUE;
   }

   pRef = hb_itemSerialRefNew( pRefList, nPos );

   pRef->value = value;
   pRef->nOffset = nOffset;
   pRef->iRefs = 0;
   pRef->iType = 0;

   return HB_FALSE;
}

/* used between hb_itemSerialSize() and hb_serializeItem() */
static void hb_itemSerialUnusedFree( PHB_REF_LIST pRefList )
{
   if( pRefList->nSize )
   {
      HB_SIZE nPos, nCount;

      for( nPos = nCount = 0; nPos < pRefList->nCount; ++nPos )
      {
         if( pRefList->pRefs[ nPos ].iRefs != 0 )
         {
            if( nCount != nPos )
               memcpy( &pRefList->pRefs[ nCount ], &pRefList->pRefs[ nPos ],
                       sizeof( HB_REF_ITEM ) );
            ++nCount;
         }
      }
      pRefList->nSize = pRefList->nCount = nCount;
      pRefList->pRefs = ( PHB_REF_ITEM )
                        hb_xrealloc( pRefList->pRefs,
                                     nCount * sizeof( HB_REF_ITEM ) );
   }
}

/* used by hb_serializeItem() for HB_IT_ARRAY and HB_IT_HASH */
static HB_BOOL hb_itemSerialValueOffset( PHB_REF_LIST pRefList, void * value,
                                         HB_SIZE nOffset, HB_SIZE * pnRef )
{
   PHB_REF_ITEM pRef;
   HB_SIZE nPos;

   if( ( pRef = hb_itemSerialValueFind( pRefList, value, &nPos ) ) != NULL )
   {
      *pnRef = pRef->nOffset;
      return pRef->nOffset < nOffset;
   }

   *pnRef = HB_SERIAL_DUMMYOFFSET;
   return HB_FALSE;
}

/* used by hb_deserializeTest()
   for HB_SERIAL_ARRAYREF*, HB_SERIAL_HASHREF*, HB_SERIAL_REF */
static HB_BOOL hb_itemSerialOffsetRef( PHB_REF_LIST pRefList, HB_SIZE nOffset )
{
   PHB_REF_ITEM pRef;
   HB_SIZE nPos;

   if( hb_itemSerialOffsetFind( pRefList, nOffset, 0, &nPos ) != NULL )
      return HB_TRUE;

   pRef = hb_itemSerialRefNew( pRefList, nPos );

   pRef->value = NULL;
   pRef->nOffset = nOffset;
   pRef->iRefs = 0;
   pRef->iType = 0;

   return HB_FALSE;
}

/* used by hb_deserializeTest() for HB_SERIAL_XHB_R */
static void hb_itemSerialTypedRef( PHB_REF_LIST pRefList, int iType,
                                   HB_SIZE nIndex )
{
   HB_SIZE nPos;

   if( hb_itemSerialOffsetFind( pRefList, nIndex, iType, &nPos ) == NULL )
   {
      PHB_REF_ITEM pRef = hb_itemSerialRefNew( pRefList, nPos );

      pRef->value = NULL;
      pRef->nOffset = nIndex;
      pRef->iRefs = 0;
      pRef->iType = iType;
   }
}

/* used by hb_deserializeItem()
   for HB_SERIAL_ARRAYREF* and HB_SERIAL_HASHREF* */
static void hb_itemSerialOffsetSet( PHB_REF_LIST pRefList, PHB_ITEM pItem,
                                    HB_SIZE nOffset )
{
   PHB_REF_ITEM pRef;
   HB_SIZE nPos;

   if( ( pRef = hb_itemSerialOffsetFind( pRefList, nOffset, 0, &nPos ) ) != NULL )
      pRef->value = ( void * ) pItem;
}

/* used by hb_deserializeItem() for HB_SERIAL_REF */
static void hb_itemSerialOffsetGet( PHB_REF_LIST pRefList, PHB_ITEM pItem,
                                    HB_SIZE nOffset )
{
   PHB_REF_ITEM pRef;
   HB_SIZE nPos;

   if( ( pRef = hb_itemSerialOffsetFind( pRefList, nOffset, 0, &nPos ) ) != NULL )
      hb_itemCopy( pItem, ( PHB_ITEM ) pRef->value );
}

/* used by hb_deserializeItem() for
   HB_SERIAL_XHB_A, HB_SERIAL_XHB_H, HB_SERIAL_XHB_Q, HB_SERIAL_XHB_O */
static void hb_itemSerialTypedSet( PHB_REF_LIST pRefList, PHB_ITEM pItem, int iType )
{
   HB_SIZE nPos = pRefList->nCount;

   while( nPos-- )
   {
      PHB_REF_ITEM pRef = &pRefList->pRefs[ nPos ];

      if( pRef->iType == iType && pRef->value == NULL )
      {
         if( ( HB_SIZE ) ++pRef->iRefs == pRef->nOffset )
            pRef->value = ( void * ) pItem;
      }
   }
}

/* used by hb_deserializeItem() for HB_SERIAL_XHB_R */
static void hb_itemSerialTypedGet( PHB_REF_LIST pRefList, PHB_ITEM pItem,
                                   int iType, HB_SIZE nIndex )
{
   PHB_REF_ITEM pRef;
   HB_SIZE nPos;

   if( ( pRef = hb_itemSerialOffsetFind( pRefList, nIndex, iType, &nPos ) ) != NULL )
   {
      if( pRef->value )
         hb_itemCopy( pItem, ( PHB_ITEM ) pRef->value );
   }
}

/* arrays and hashes which nested items are serialized, items are
   serialized in a loop instead of recursive calls */
typedef struct
{
   PHB_ITEM pItem;      /* array or hash */
   HB_SIZE  nIndex;     /* number of processed nested items */
   HB_SIZE  nLen;       /* number of items in array or pairs in hash */
   HB_SIZE  nRef;       /* reference offset used by hb_serializeItem() */
   int      iState;     /* hash: 0 - default value, 1 - length, 2 - pairs */
} HB_SERIAL_NESTED, * PHB_SERIAL_NESTED;

typedef struct
{
   PHB_SERIAL_NESTED pStack;
   HB_SIZE           nSize;
   HB_SIZE           nCount;
   /* with HB_SERIALIZE_IGNOREREF: set of arrays and hashes which are
      being serialized, used to detect cyclic references */
   void **           pOpen;
   HB_SIZE           nOpenMask;
   HB_SIZE           nOpenCount;
} HB_SERIAL_STACK, * PHB_SERIAL_STACK;

static void hb_itemSerialStackInit( PHB_SERIAL_STACK pStack )
{
   pStack->pStack = NULL;
   pStack->nSize = pStack->nCount = 0;
   pStack->pOpen = NULL;
   pStack->nOpenMask = pStack->nOpenCount = 0;
}

static void hb_itemSerialStackFree( PHB_SERIAL_STACK pStack )
{
   if( pStack->pStack )
      hb_xfree( pStack->pStack );
   if( pStack->pOpen )
      hb_xfree( pStack->pOpen );
}

static HB_SIZE hb_itemSerialOpenSlot( PHB_SERIAL_STACK pStack, void * pValue )
{
   HB_SIZE nSlot = ( ( HB_SIZE ) ( ( HB_PTRUINT ) pValue >> 4 ) * 0x9E3779B1UL ) &
                   pStack->nOpenMask;

   while( pStack->pOpen[ nSlot ] && pStack->pOpen[ nSlot ] != pValue )
      nSlot = ( nSlot + 1 ) & pStack->nOpenMask;

   return nSlot;
}

/* returns HB_TRUE if the array or hash is being serialized, i.e. it
   references itself directly or by nested items */
static HB_BOOL hb_itemSerialIsOpen( PHB_SERIAL_STACK pStack, void * pValue )
{
   return pStack->nOpenCount != 0 &&
          pStack->pOpen[ hb_itemSerialOpenSlot( pStack, pValue ) ] != NULL;
}

static void hb_itemSerialOpenAdd( PHB_SERIAL_STACK pStack, void * pValue )
{
   if( ( pStack->nOpenCount + 1 ) * 2 > pStack->nOpenMask )
   {
      void ** pOld = pStack->pOpen;
      HB_SIZE nOld = pStack->pOpen ? pStack->nOpenMask + 1 : 0, n;

      pStack->nOpenMask = pStack->nOpenMask ? ( pStack->nOpenMask << 1 ) + 1 : 63;
      pStack->pOpen = ( void ** ) hb_xgrabz( ( pStack->nOpenMask + 1 ) * sizeof( void * ) );
      for( n = 0; n < nOld; ++n )
      {
         if( pOld[ n ] )
            pStack->pOpen[ hb_itemSerialOpenSlot( pStack, pOld[ n ] ) ] = pOld[ n ];
      }
      if( pOld )
         hb_xfree( pOld );
   }
   pStack->pOpen[ hb_itemSerialOpenSlot( pStack, pValue ) ] = pValue;
   pStack->nOpenCount++;
}

static void hb_itemSerialOpenDel( PHB_SERIAL_STACK pStack, void * pValue )
{
   HB_SIZE nSlot = hb_itemSerialOpenSlot( pStack, pValue ), nNext = nSlot;

   if( pStack->pOpen[ nSlot ] == NULL )
      return;

   /* backward shift deletion */
   for( ;; )
   {
      HB_SIZE nHome;

      nNext = ( nNext + 1 ) & pStack->nOpenMask;
      if( pStack->pOpen[ nNext ] == NULL )
         break;
      nHome = ( ( HB_SIZE ) ( ( HB_PTRUINT ) pStack->pOpen[ nNext ] >> 4 ) * 0x9E3779B1UL ) &
              pStack->nOpenMask;
      if( nSlot <= nNext ? ( nSlot < nHome && nHome <= nNext ) :
                           ( nSlot < nHome || nHome <= nNext ) )
         continue;
      pStack->pOpen[ nSlot ] = pStack->pOpen[ nNext ];
      nSlot = nNext;
   }
   pStack->pOpen[ nSlot ] = NULL;
   pStack->nOpenCount--;
}

static void * hb_itemSerialId( PHB_ITEM pItem )
{
   return HB_IS_HASH( pItem ) ? hb_hashId( pItem ) : hb_arrayId( pItem );
}

static void hb_itemSerialPush( PHB_SERIAL_STACK pStack, PHB_ITEM pItem,
                               HB_SIZE nRef, int iFlags )
{
   PHB_SERIAL_NESTED pNested;

   if( iFlags & HB_SERIALIZE_IGNOREREF )
      hb_itemSerialOpenAdd( pStack, hb_itemSerialId( pItem ) );

   if( pStack->nCount == pStack->nSize )
   {
      pStack->nSize += pStack->nSize ? pStack->nSize >> 1 : 16;
      pStack->pStack = ( PHB_SERIAL_NESTED )
               hb_xrealloc( pStack->pStack, pStack->nSize * sizeof( HB_SERIAL_NESTED ) );
   }
   pNested = &pStack->pStack[ pStack->nCount++ ];
   pNested->pItem = pItem;
   pNested->nIndex = 0;
   pNested->nRef = nRef;
   if( HB_IS_HASH( pItem ) )
   {
      pNested->nLen = hb_hashLen( pItem );
      pNested->iState = hb_hashGetDefault( pItem ) ? 0 : 1;
   }
   else
   {
      pNested->nLen = hb_arrayLen( pItem );
      pNested->iState = 2;
   }
}

/* returns the next nested item to serialize or NULL when all are done,
   *pfLength is set when length of hash should be stored before */
static PHB_ITEM hb_itemSerialNext( PHB_SERIAL_STACK pStack, HB_BOOL * pfLength )
{
   *pfLength = HB_FALSE;
   while( pStack->nCount )
   {
      PHB_SERIAL_NESTED pNested = &pStack->pStack[ pStack->nCount - 1 ];

      if( HB_IS_HASH( pNested->pItem ) )
      {
         if( pNested->iState == 0 )
         {
            pNested->iState = 1;
            return hb_hashGetDefault( pNested->pItem );
         }
         else if( pNested->iState == 1 )
         {
            pNested->iState = 2;
            *pfLength = HB_TRUE;
            return NULL;
         }
         else if( pNested->nIndex < ( pNested->nLen << 1 ) )
         {
            HB_SIZE nPos = ( pNested->nIndex >> 1 ) + 1;
            return ( pNested->nIndex++ & 1 ) ?
                   hb_hashGetValueAt( pNested->pItem, nPos ) :
                   hb_hashGetKeyAt( pNested->pItem, nPos );
         }
      }
      else if( pNested->nIndex < pNested->nLen )
         return hb_arrayGetItemPtr( pNested->pItem, ++pNested->nIndex );

      if( pStack->nOpenCount )
         hb_itemSerialOpenDel( pStack, hb_itemSerialId( pNested->pItem ) );
      pStack->nCount--;
   }
   return NULL;
}

static HB_SIZE hb_itemSerialLenSize( HB_SIZE nLen )
{
   return nLen <= 255 ? 2 : ( nLen <= UINT16_MAX ? 3 : 5 );
}

static HB_SIZE hb_itemSerialSizeOne( PHB_ITEM pItem, int iFlags,
                                     PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                                     PHB_REF_LIST pRefList, HB_SIZE nOffset,
                                     PHB_SERIAL_STACK pStack )
{
   HB_SIZE nSize, nLen, u;
   HB_MAXINT lVal;
   HB_USHORT uiClass;
   const char * szVal;

   if( HB_IS_BYREF( pItem ) )
      pItem = hb_itemUnRef( pItem );

   /* cyclic reference with HB_SERIALIZE_IGNOREREF is stored as NIL */
   if( pStack->nOpenCount && ( HB_IS_ARRAY( pItem ) || HB_IS_HASH( pItem ) ) &&
       hb_itemSerialIsOpen( pStack, hb_itemSerialId( pItem ) ) )
      return 1;

   switch( hb_itemType( pItem ) )
   {
      case HB_IT_NIL:
      case HB_IT_LOGICAL:
         nSize = 1;
         break;

      case HB_IT_DATE:
         nSize = 4;
         break;

      case HB_IT_TIMESTAMP:
         nSize = 9;
         break;

      case HB_IT_INTEGER:
      case HB_IT_LONG:
         lVal = hb_itemGetNInt( pItem );
         if( lVal == 0 )
            nSize = ( iFlags & HB_SERIALIZE_NUMSIZE ) ? 2 : 1;
         else if( HB_LIM_INT8( lVal ) )
            nSize = 2;
         else if( HB_LIM_INT16( lVal ) )
            nSize = 3;
         else if( HB_LIM_INT24( lVal ) )
            nSize = 4;
         else if( HB_LIM_INT32( lVal ) )
            nSize = 5;
         else
            nSize = 9;
         if( iFlags & HB_SERIALIZE_NUMSIZE )
            nSize++;
         break;

      case HB_IT_DOUBLE:
         if( iFlags & HB_SERIALIZE_NUMSIZE )
            nSize = 11;
         else
            nSize = ( hb_itemGetND( pItem ) == 0.0 ) ? 1 : 9;
         break;

      case HB_IT_SYMBOL:
         nSize = 2 + strlen( hb_itemGetSymbol( pItem )->szName );
         break;

      case HB_IT_STRING:
      case HB_IT_MEMO:
         szVal = hb_itemGetCPtr( pItem );
         nLen = hb_itemGetCLen( pItem );
         if( nLen == 0 )
            nSize = 1;
         else
         {
            u = nLen;
            while( u && szVal[ u - 1 ] == ' ' )
               --u;
            u = nLen - u;
            nLen = hb_cdpnDupLen( szVal, nLen, cdpIn, cdpOut );
            if( nLen <= 255 )
               nSize = u > 1 ? nLen - u + 3 : nLen + 2;
            else if( nLen <= UINT16_MAX )
               nSize = u > 2 ? nLen - u + 5 : nLen + 3;
            else
               nSize = u > 4 ? nLen - u + 9 : nLen + 5;
         }
         break;

      case HB_IT_ARRAY:
         nSize = 0;
         uiClass = hb_objGetClass( pItem );
         if( uiClass )
         {
            const char * szClass = hb_clsName( uiClass ),
                       * szFunc = hb_clsFuncName( uiClass );
            if( szClass && szFunc )
               nSize += strlen( szClass ) + strlen( szFunc ) + 3;
         }
         if( ( iFlags & HB_SERIALIZE_IGNOREREF ) == 0 && hb_arrayRefs( pItem ) > 1 &&
             hb_itemSerialValueRef( pRefList, hb_arrayId( pItem ), nOffset + nSize ) )
         {
            nSize = 5;
         }
         else
         {
            nSize += hb_itemSerialLenSize( hb_arrayLen( pItem ) );
            if( hb_arrayLen( pItem ) )
               hb_itemSerialPush( pStack, pItem, 0, iFlags );
         }
         break;

      case HB_IT_HASH:
         if( ( iFlags & HB_SERIALIZE_IGNOREREF ) == 0 && hb_hashRefs( pItem ) > 1 &&
             hb_itemSerialValueRef( pRefList, hb_hashId( pItem ), nOffset ) )
         {
            nSize = 5;
         }
         else
         {
            if( ( hb_hashGetFlags( pItem ) & ~HB_HASH_RESORT ) != HB_HASH_FLAG_DEFAULT )
               nSize = 3;
            else
               nSize = 0;
            if( hb_hashGetDefault( pItem ) )
               nSize++;
            /* default value, length and pairs are added by the caller */
            hb_itemSerialPush( pStack, pItem, 0, iFlags );
         }
         break;

      default:
         /* map to NIL */
         nSize = 1;
   }

   return nSize;
}

static HB_SIZE hb_itemSerialSize( PHB_ITEM pItem, int iFlags,
                                  PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                                  PHB_REF_LIST pRefList, HB_SIZE nOffset )
{
   HB_SERIAL_STACK stack;
   HB_SIZE nStart = nOffset;
   HB_BOOL fLength;

   hb_itemSerialStackInit( &stack );

   do
   {
      if( pItem )
         nOffset += hb_itemSerialSizeOne( pItem, iFlags, cdpIn, cdpOut,
                                          pRefList, nOffset, &stack );
      pItem = hb_itemSerialNext( &stack, &fLength );
      if( fLength )
         nOffset += hb_itemSerialLenSize( stack.pStack[ stack.nCount - 1 ].nLen );
   }
   while( pItem || fLength );

   hb_itemSerialStackFree( &stack );

   return nOffset - nStart;
}

static HB_SIZE hb_serializeOne( PHB_ITEM pItem, HB_BOOL iFlags,
                                PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                                HB_UCHAR * pBuffer, HB_SIZE nOffset,
                                PHB_REF_LIST pRefList, PHB_SERIAL_STACK pStack )
{
   HB_MAXINT lVal;
   double d;
   int iWidth, iDecimal;
   long l, l2;
   const char * szVal;
   HB_SIZE nRef, nLen, n;

   if( HB_IS_BYREF( pItem ) )
      pItem = hb_itemUnRef( pItem );

   /* cyclic reference with HB_SERIALIZE_IGNOREREF is stored as NIL */
   if( pStack->nOpenCount && ( HB_IS_ARRAY( pItem ) || HB_IS_HASH( pItem ) ) &&
       hb_itemSerialIsOpen( pStack, hb_itemSerialId( pItem ) ) )
   {
      pBuffer[ nOffset++ ] = HB_SERIAL_NIL;
      return nOffset;
   }

   switch( hb_itemType( pItem ) )
   {
      case HB_IT_NIL:
         pBuffer[ nOffset++ ] = HB_SERIAL_NIL;
         break;

      case HB_IT_LOGICAL:
         pBuffer[ nOffset++ ] = hb_itemGetL( pItem ) ? HB_SERIAL_TRUE : HB_SERIAL_FALSE;
         break;

      case HB_IT_DATE:
         pBuffer[ nOffset++ ] = HB_SERIAL_DATE;
         l = hb_itemGetDL( pItem );
         HB_PUT_LE_UINT24( &pBuffer[ nOffset ], l );
         nOffset += 3;
         break;

      case HB_IT_TIMESTAMP:
         pBuffer[ nOffset++ ] = HB_SERIAL_TIMESTAMP;
         hb_itemGetTDT( pItem, &l, &l2 );
         HB_PUT_LE_UINT32( &pBuffer[ nOffset ], l );
         nOffset += 4;
         HB_PUT_LE_UINT32( &pBuffer[ nOffset ], l2 );
         nOffset += 4;
         break;

      case HB_IT_INTEGER:
      case HB_IT_LONG:
         lVal = hb_itemGetNInt( pItem );
         if( iFlags & HB_SERIALIZE_NUMSIZE )
         {
            hb_itemGetNLen( pItem, &iWidth, NULL );
            if( HB_LIM_INT8( lVal ) )
            {
               pBuffer[ nOffset++ ] = HB_SERIAL_INT8NUM;
               pBuffer[ nOffset++ ] = ( HB_UCHAR ) lVal;
            }
            else if( HB_LIM_INT16( lVal ) )
            {
               pBuffer[ nOffset++ ] = HB_SERIAL_INT16NUM;
               HB_PUT_LE_UINT16( &pBuffer[ nOffset ], lVal );
               nOffset += 2;
            }
            else if( HB_LIM_INT24( lVal ) )
            {
               pBuffer[ nOffset++ ] = HB_SERIAL_INT24NUM;
               HB_PUT_LE_UINT24( &pBuffer[ nOffset ], lVal );
               nOffset += 3;
            }
            else if( HB_LIM_INT32( lVal ) )
            {
               pBuffer[ nOffset++ ] = HB_SERIAL_INT32NUM;
               HB_PUT_LE_UINT32( &pBuffer[ nOffset ], lVal );
               nOffset += 4;
            }
            else
            {
               pBuffer[ nOffset++ ] = HB_SERIAL_INT64NUM;
               HB_PUT_LE_UINT64( &pBuffer[ nOffset ], lVal );
               nOffset += 8;
            }
            pBuffer[ nOffset++ ] = ( HB_UCHAR ) iWidth;
         }
         else if( lVal == 0 )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_ZERO;
         }
         else if( HB_LIM_INT8( lVal ) )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_INT8;
            pBuffer[ nOffset++ ] = ( HB_UCHAR ) lVal;
         }
         else if( HB_LIM_INT16( lVal ) )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_INT16;
            HB_PUT_LE_UINT16( &pBuffer[ nOffset ], lVal );
            nOffset += 2;
         }
         else if( HB_LIM_INT24( lVal ) )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_INT24;
            HB_PUT_LE_UINT24( &pBuffer[ nOffset ], lVal );
            nOffset += 3;
         }
         else if( HB_LIM_INT32( lVal ) )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_INT32;
            HB_PUT_LE_UINT32( &pBuffer[ nOffset ], lVal );
            nOffset += 4;
         }
         else
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_INT64;
            HB_PUT_LE_UINT64( &pBuffer[ nOffset ], lVal );
            nOffset += 8;
         }
         break;

      case HB_IT_DOUBLE:
         d = hb_itemGetND( pItem );
         if( iFlags & HB_SERIALIZE_NUMSIZE )
         {
            hb_itemGetNLen( pItem, &iWidth, &iDecimal );
            pBuffer[ nOffset++ ] = HB_SERIAL_DBLNUM;
            HB_PUT_LE_DOUBLE( &pBuffer[ nOffset ], d );
            nOffset += 8;
            pBuffer[ nOffset++ ] = ( HB_UCHAR ) iWidth;
            pBuffer[ nOffset++ ] = ( HB_UCHAR ) iDecimal;
         }
         else if( d == 0.0 )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_ZERO;
         }
         else
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_DOUBLE;
            HB_PUT_LE_DOUBLE( &pBuffer[ nOffset ], d );
            nOffset += 8;
         }
         break;

      case HB_IT_SYMBOL:
         szVal = hb_itemGetSymbol( pItem )->szName;
         nLen = strlen( szVal );
         if( nLen > 0xFF )
            nLen = 0xFF;
         pBuffer[ nOffset++ ] = HB_SERIAL_SYMBOL;
         pBuffer[ nOffset++ ] = ( HB_UCHAR ) nLen;
         memcpy( &pBuffer[ nOffset ], szVal, nLen );
         nOffset += nLen;
         break;

      case HB_IT_STRING:
      case HB_IT_MEMO:
         szVal = hb_itemGetCPtr( pItem );
         nLen = hb_itemGetCLen( pItem );
         if( nLen == 0 )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_STRNUL;
         }
         else
         {
            HB_SIZE nSize = n = nLen;
            while( n && szVal[ n - 1 ] == ' ' )
               --n;
            n = nLen - n;
            nLen = hb_cdpnDupLen( szVal, nLen, cdpIn, cdpOut );
            if( nLen <= 255 )
            {
               if( n > 1 )
               {
                  nLen -= n;
                  nSize -= n;
                  pBuffer[ nOffset++ ] = HB_SERIAL_STRPAD8;
                  pBuffer[ nOffset++ ] = ( HB_UCHAR ) nLen;
                  pBuffer[ nOffset++ ] = ( HB_UCHAR ) n;
               }
               else
               {
                  pBuffer[ nOffset++ ] = HB_SERIAL_STRING8;
                  pBuffer[ nOffset++ ] = ( HB_UCHAR ) nLen;
               }
            }
            else if( nLen <= UINT16_MAX )
            {
               if( n > 2 )
               {
                  nLen -= n;
                  nSize -= n;
                  pBuffer[ nOffset++ ] = HB_SERIAL_STRPAD16;
                  HB_PUT_LE_UINT16( &pBuffer[ nOffset ], nLen );
                  nOffset += 2;
                  HB_PUT_LE_UINT16( &pBuffer[ nOffset ], n );
                  nOffset += 2;
               }
               else
               {
                  pBuffer[ nOffset++ ] = HB_SERIAL_STRING16;
                  HB_PUT_LE_UINT16( &pBuffer[ nOffset ], nLen );
                  nOffset += 2;
               }
            }
            else
            {
               if( n > 4 )
               {
                  nLen -= n;
                  nSize -= n;
                  pBuffer[ nOffset++ ] = HB_SERIAL_STRPAD32;
                  HB_PUT_LE_UINT32( &pBuffer[ nOffset ], nLen );
                  nOffset += 4;
                  HB_PUT_LE_UINT32( &pBuffer[ nOffset ], n );
                  nOffset += 4;
               }
               else
               {
                  pBuffer[ nOffset++ ] = HB_SERIAL_STRING32;
                  HB_PUT_LE_UINT32( &pBuffer[ nOffset ], nLen );
                  nOffset += 4;
               }
            }
            n = nLen;
            hb_cdpnDup2( szVal, nSize, ( char * ) &pBuffer[ nOffset ], &n,
                         cdpIn, cdpOut );
            nOffset += nLen;
         }
         break;

      case HB_IT_ARRAY:
         nRef = HB_SERIAL_DUMMYOFFSET;
         if( hb_arrayRefs( pItem ) > 1 &&
             hb_itemSerialValueOffset( pRefList, hb_arrayId( pItem ), nOffset, &nRef ) )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_REF;
            HB_PUT_LE_UINT32( &pBuffer[ nOffset ], nRef );
            nOffset += 4;
         }
         else
         {
            HB_USHORT uiClass = hb_objGetClass( pItem );
            if( uiClass )
            {
               const char * szClass = hb_clsName( uiClass ),
                          * szFunc = hb_clsFuncName( uiClass );
               if( szClass && szFunc )
               {
                  pBuffer[ nOffset++ ] = HB_SERIAL_OBJ;
                  nLen = strlen( szClass ) + 1;
                  memcpy( &pBuffer[ nOffset ], szClass, nLen );
                  nOffset += nLen;
                  nLen = strlen( szFunc ) + 1;
                  memcpy( &pBuffer[ nOffset ], szFunc, nLen );
                  nOffset += nLen;
               }
            }
            nLen = hb_arrayLen( pItem );
            if( nLen <= 255 )
            {
               pBuffer[ nOffset++ ] = nRef == HB_SERIAL_DUMMYOFFSET ?
                                      HB_SERIAL_ARRAY8 : HB_SERIAL_ARRAYREF8;
               pBuffer[ nOffset++ ] = ( HB_UCHAR ) nLen;
            }
            else if( nLen <= UINT16_MAX )
            {
               pBuffer[ nOffset++ ] = nRef == HB_SERIAL_DUMMYOFFSET ?
                                      HB_SERIAL_ARRAY16 : HB_SERIAL_ARRAYREF16;
               HB_PUT_LE_UINT16( &pBuffer[ nOffset ], nLen );
               nOffset += 2;
            }
            else
            {
               pBuffer[ nOffset++ ] = nRef == HB_SERIAL_DUMMYOFFSET ?
                                      HB_SERIAL_ARRAY32 : HB_SERIAL_ARRAYREF32;
               HB_PUT_LE_UINT32( &pBuffer[ nOffset ], nLen );
               nOffset += 4;
            }
            if( nLen )
               hb_itemSerialPush( pStack, pItem, nRef, iFlags );
         }
         break;

      case HB_IT_HASH:
         nRef = HB_SERIAL_DUMMYOFFSET;
         if( hb_hashRefs( pItem ) > 1 &&
             hb_itemSerialValueOffset( pRefList, hb_hashId( pItem ), nOffset, &nRef ) )
         {
            pBuffer[ nOffset++ ] = HB_SERIAL_REF;
            HB_PUT_LE_UINT32( &pBuffer[ nOffset ], nRef );
            nOffset += 4;
         }
         else
         {
            int iHashFlags = hb_hashGetFlags( pItem );
            PHB_ITEM pDefVal = hb_hashGetDefault( pItem );

            if( ( iHashFlags & ~HB_HASH_RESORT ) != HB_HASH_FLAG_DEFAULT )
            {
               pBuffer[ nOffset++ ] = HB_SERIAL_HASHFLAGS;
               HB_PUT_LE_UINT16( &pBuffer[ nOffset ], iHashFlags );
               nOffset += 2;
            }
            if( pDefVal )
               pBuffer[ nOffset++ ] = HB_SERIAL_HASHDEFVAL;
            /* default value, length and pairs are stored by the caller */
            hb_itemSerialPush( pStack, pItem, nRef, iFlags );
         }
         break;

      default:
         /* map to NIL */
         pBuffer[ nOffset++ ] = HB_SERIAL_NIL;
         break;
   }

   return nOffset;
}

/* stores length of hash after its default value */
static HB_SIZE hb_serializeHashLen( PHB_SERIAL_NESTED pNested,
                                    HB_UCHAR * pBuffer, HB_SIZE nOffset )
{
   HB_SIZE nLen = pNested->nLen;
   HB_BOOL fRef = pNested->nRef != HB_SERIAL_DUMMYOFFSET;

   if( nLen <= 255 )
   {
      pBuffer[ nOffset++ ] = fRef ? HB_SERIAL_HASHREF8 : HB_SERIAL_HASH8;
      pBuffer[ nOffset++ ] = ( HB_UCHAR ) nLen;
   }
   else if( nLen <= UINT16_MAX )
   {
      pBuffer[ nOffset++ ] = fRef ? HB_SERIAL_HASHREF16 : HB_SERIAL_HASH16;
      HB_PUT_LE_UINT16( &pBuffer[ nOffset ], nLen );
      nOffset += 2;
   }
   else
   {
      pBuffer[ nOffset++ ] = fRef ? HB_SERIAL_HASHREF32 : HB_SERIAL_HASH32;
      HB_PUT_LE_UINT32( &pBuffer[ nOffset ], nLen );
      nOffset += 4;
   }
   return nOffset;
}

static HB_SIZE hb_serializeItem( PHB_ITEM pItem, HB_BOOL iFlags,
                                 PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                                 HB_UCHAR * pBuffer, HB_SIZE nOffset,
                                 PHB_REF_LIST pRefList )
{
   HB_SERIAL_STACK stack;
   HB_BOOL fLength;

   hb_itemSerialStackInit( &stack );

   do
   {
      if( pItem )
         nOffset = hb_serializeOne( pItem, iFlags, cdpIn, cdpOut, pBuffer,
                                    nOffset, pRefList, &stack );
      pItem = hb_itemSerialNext( &stack, &fLength );
      if( fLength )
         nOffset = hb_serializeHashLen( &stack.pStack[ stack.nCount - 1 ],
                                        pBuffer, nOffset );
   }
   while( pItem || fLength );

   hb_itemSerialStackFree( &stack );

   return nOffset;
}

static HB_BOOL hb_deserializeTest( const HB_UCHAR ** pBufferPtr, HB_SIZE * pnSize,
                                   HB_SIZE nOffset, PHB_REF_LIST pRefList )
{
   /* items are tested in a loop instead of recursive calls, nested items
      follow their array or hash, so it's enough to count them */
   HB_SIZE nPending = 1;

   do
   {
      const HB_UCHAR * pBuffer = *pBufferPtr;
      HB_SIZE nSize = *pnSize, nLen = 0;

      if( nSize == 0 )
         return HB_FALSE;

      switch( *pBuffer++ )
      {
         case HB_SERIAL_NIL:
         case HB_SERIAL_TRUE:
         case HB_SERIAL_FALSE:
         case HB_SERIAL_ZERO:
         case HB_SERIAL_STRNUL:
            nSize = 1;
            break;
         case HB_SERIAL_INT8:
            nSize = 2;
            break;
         case HB_SERIAL_INT8NUM:
         case HB_SERIAL_INT16:
            nSize = 3;
            break;
         case HB_SERIAL_INT16NUM:
         case HB_SERIAL_INT24:
         case HB_SERIAL_DATE:
            nSize = 4;
            break;
         case HB_SERIAL_INT24NUM:
         case HB_SERIAL_INT32:
            nSize = 5;
            break;
         case HB_SERIAL_INT32NUM:
            nSize = 6;
            break;
         case HB_SERIAL_INT64:
         case HB_SERIAL_DOUBLE:
         case HB_SERIAL_TIMESTAMP:
            nSize = 9;
            break;
         case HB_SERIAL_INT64NUM:
            nSize = 10;
            break;
         case HB_SERIAL_DBLNUM:
            nSize = 11;
            break;
         case HB_SERIAL_SYMBOL:
         case HB_SERIAL_STRING8:
            nSize = 2 + ( nSize >= 2 ? *pBuffer : nSize );
            break;
         case HB_SERIAL_STRING16:
            nSize = 3 + ( nSize >= 3 ? HB_GET_LE_UINT16( pBuffer ) : nSize );
            break;
         case HB_SERIAL_STRING32:
            nSize = 5 + ( nSize >= 5 ? HB_GET_LE_UINT32( pBuffer ) : nSize );
            break;
         case HB_SERIAL_STRPAD8:
            nSize = 3 + ( nSize >= 3 ? *pBuffer : nSize );
            break;
         case HB_SERIAL_STRPAD16:
            nSize = 5 + ( nSize >= 5 ? HB_GET_LE_UINT16( pBuffer ) : nSize );
            break;
         case HB_SERIAL_STRPAD32:
            nSize = 9 + ( nSize >= 9 ? HB_GET_LE_UINT32( pBuffer ) : nSize );
            break;
         case HB_SERIAL_ARRAYREF8:
            if( hb_itemSerialOffsetRef( pRefList, nOffset ) )
               return HB_FALSE;
            /* fallthrough */
         case HB_SERIAL_ARRAY8:
            if( nSize >= 2 )
            {
               nSize = 2;
               nLen = *pBuffer;
            }
            else
               nSize++;
            break;
         case HB_SERIAL_ARRAYREF16:
            if( hb_itemSerialOffsetRef( pRefList, nOffset ) )
               return HB_FALSE;
            /* fallthrough */
         case HB_SERIAL_ARRAY16:
            if( nSize >= 3 )
            {
               nSize = 3;
               nLen = HB_GET_LE_UINT16( pBuffer );
            }
            else
               nSize++;
            break;
         case HB_SERIAL_ARRAYREF32:
            if( hb_itemSerialOffsetRef( pRefList, nOffset ) )
               return HB_FALSE;
            /* fallthrough */
         case HB_SERIAL_ARRAY32:
            if( nSize >= 5 )
            {
               nSize = 5;
               nLen = HB_GET_LE_UINT32( pBuffer );
            }
            else
               nSize++;
            break;
         case HB_SERIAL_HASHREF8:
            if( hb_itemSerialOffsetRef( pRefList, nOffset ) )
               return HB_FALSE;
            /* fallthrough */
         case HB_SERIAL_HASH8:
            if( nSize >= 2 )
            {
               nSize = 2;
               nLen = ( HB_SIZE ) *pBuffer << 1;
            }
            else
               nSize++;
            break;
         case HB_SERIAL_HASHREF16:
            if( hb_itemSerialOffsetRef( pRefList, nOffset ) )
               return HB_FALSE;
            /* fallthrough */
         case HB_SERIAL_HASH16:
            if( nSize >= 3 )
            {
               nSize = 3;
               nLen = ( HB_SIZE ) HB_GET_LE_UINT16( pBuffer ) << 1;
            }
            else
               nSize++;
            break;
         case HB_SERIAL_HASHREF32:
            if( hb_itemSerialOffsetRef( pRefList, nOffset ) )
               return HB_FALSE;
            /* fallthrough */
         case HB_SERIAL_HASH32:
            if( nSize >= 5 )
            {
               nSize = 5;
               nLen = HB_GET_LE_UINT32( pBuffer );
               /* each item needs at least one byte */
               if( nLen > ( *pnSize >> 1 ) )
                  return HB_FALSE;
               nLen <<= 1;
            }
            else
               nSize++;
            break;
         case HB_SERIAL_REF:
            if( ! hb_itemSerialOffsetRef( pRefList, HB_GET_LE_UINT32( pBuffer ) ) )
               return HB_FALSE;
            nSize = 5;
            break;
         case HB_SERIAL_OBJ:
            nLen = hb_strnlen( ( const char * ) pBuffer, nSize - 1 ) + 1;
            if( nLen >= nSize )
               nSize++;
            else
            {
               nLen += hb_strnlen( ( const char * ) pBuffer + nLen, nSize - nLen - 1 ) + 2;
               if( nLen >= nSize )
                  nSize++;
               else
                  nSize = nLen;
            }
            nLen = 1;
            break;
         case HB_SERIAL_HASHFLAGS:
            nSize = 3;
            nLen = 1;
            break;
         case HB_SERIAL_HASHDEFVAL:
            nSize = 1;
            nLen = 2;
            break;
         case HB_SERIAL_ZCOMPRESS:
            nSize = 9 + ( nSize >= 9 ? HB_GET_LE_UINT32( pBuffer ) : nSize );
            break;

         /* xHarbour types */
         case HB_SERIAL_XHB_C:
            nSize = 9 + ( nSize >= 9 ? HB_SER_GET_BE_SIZE( pBuffer ) : nSize );
            break;
         case HB_SERIAL_XHB_L:
            nSize = 2;
            break;
         case HB_SERIAL_XHB_N:
            if( nSize >= 2 && *pBuffer == 'X' )
               /* this is workaround for bug in xHarbour serialization code */
               nSize = 20;
            else
               nSize = 10;
            break;
         case HB_SERIAL_XHB_D:
         case HB_SERIAL_XHB_T:
            nSize = 9;
            break;
         case HB_SERIAL_XHB_Z:
            nSize = 1;
            break;
         case HB_SERIAL_XHB_A:
            if( nSize >= 9 )
            {
               nSize = 9;
               nLen = HB_SER_GET_BE_SIZE( pBuffer );
            }
            else
               nSize++;
            break;
         case HB_SERIAL_XHB_B:
            nSize = 1;
            nLen = 1;
            break;
         case HB_SERIAL_XHB_H:
            if( nSize >= 9 )
            {
               nSize = 9;
               nLen = HB_SER_GET_BE_SIZE( pBuffer );
               if( nLen > ( *pnSize >> 1 ) )
                  return HB_FALSE;
               nLen <<= 1;
            }
            else
               nSize++;
            break;
         case HB_SERIAL_XHB_O:
            if( nSize >= 9 )
            {
               nSize = 9;
               nLen = HB_SER_GET_BE_SIZE( pBuffer );
               if( nLen > ( *pnSize >> 1 ) )
                  return HB_FALSE;
               nLen = ( nLen << 1 ) + 1;
            }
            else
               nSize++;
            break;
         case HB_SERIAL_XHB_Q:
            if( nSize >= 18 && pBuffer[ 8 ] == HB_SERIAL_XHB_C )
            {
               HB_SIZE nData = HB_SER_GET_BE_SIZE( pBuffer );
               if( nData >= 9 && nData - 9 >=
                   HB_SER_GET_BE_SIZE( &pBuffer[ 9 ] ) )
                  nSize = 9 + nData;
               else
                  nSize++;
            }
            else
               nSize++;
            nSize = 9 + ( nSize >= 9 ? HB_SER_GET_BE_SIZE( pBuffer ) : nSize );
            break;
         case HB_SERIAL_XHB_R:
            if( nSize++ >= 10 )
            {
               switch( pBuffer[ 0 ] )
               {
                  case HB_SERIAL_XHB_A:
                  case HB_SERIAL_XHB_H:
                  case HB_SERIAL_XHB_O:
                     hb_itemSerialTypedRef( pRefList, pBuffer[ 0 ],
                                 HB_SER_GET_BE_SIZE( &pBuffer[ 1 ] ) );
                     /* fallthrough */
                  case HB_SERIAL_XHB_B:
                     /* we do not support xHarbour codeblock deserialization: HB_RestoreBlock( pItem ) */
                     nSize = 10;
                     break;
               }
            }
            break;

         default:
            nSize = 1;
            break;
      }

      /* each nested item needs at least one byte, it also protects
         against overflow of nPending */
      if( nSize > *pnSize || nLen > *pnSize - nSize )
         return HB_FALSE;

      *pnSize -= nSize;
      *pBufferPtr += nSize;
      nOffset += nSize;
      nPending += nLen;
   }
   while( --nPending );

   return HB_TRUE;
}

/* Items are deserialized in a loop instead of recursive calls. Nested
 * items and actions which have to be done after them are stored as tasks.
 */

/* maximal depth of compressed data inside compressed data */
#define HB_DESERIAL_ZDEPTH_MAX   16

/* HB_DESERIAL_HASHFLAGS task only adds the flags (HB_SERIAL_XHB_H) */
#define HB_DESERIAL_FLAGS_ADD    0x10000

#define HB_DESERIAL_ITEM         0  /* deserialize item */
#define HB_DESERIAL_ARRAY        1  /* deserialize next array item */
#define HB_DESERIAL_HASH         2  /* deserialize next hash pair */
#define HB_DESERIAL_OBJCLASS     3  /* set object class */
#define HB_DESERIAL_HASHFLAGS    4  /* set hash flags */
#define HB_DESERIAL_HASHDEFVAL   5  /* set hash default value */
#define HB_DESERIAL_CLEAR        6  /* clear item */
#define HB_DESERIAL_REPEAT       7  /* deserialize item nCount times */
#define HB_DESERIAL_XHBOBJ       8  /* create xHarbour object */
#define HB_DESERIAL_XHBPAIRS     9  /* deserialize next message and value */
#define HB_DESERIAL_XHBSEND      10 /* send the message to the object */
#define HB_DESERIAL_XHBEND       11 /* finish xHarbour object */
#define HB_DESERIAL_XHBPERSIST   12 /* load HBPERSISTENT text */

typedef struct
{
   int          iTask;
   PHB_ITEM     pItem;
   PHB_ITEM     pMsg;
   PHB_ITEM     pVal;
   HB_SIZE      nCount;
   HB_SIZE      nIndex;
   const char * szClass;
   const char * szFunc;
} HB_DESERIAL_TASK, * PHB_DESERIAL_TASK;

typedef struct
{
   PHB_CODEPAGE      cdpIn;
   PHB_CODEPAGE      cdpOut;
   const HB_UCHAR *  pBuffer;
   HB_SIZE           nOffset;
   PHB_REF_LIST      pRefList;
   int               iDepth;
   PHB_DESERIAL_TASK pTasks;
   HB_SIZE           nTasks;
   HB_SIZE           nSize;
   /* temporary items released at the end, the list of references
      can point to them */
   PHB_ITEM *        pTemp;
   HB_SIZE           nTemp;
   HB_SIZE           nTempSize;
} HB_DESERIAL_CTX, * PHB_DESERIAL_CTX;

static PHB_ITEM hb_deserialTemp( PHB_DESERIAL_CTX pCtx )
{
   if( pCtx->nTemp == pCtx->nTempSize )
   {
      pCtx->nTempSize += pCtx->nTempSize ? pCtx->nTempSize >> 1 : 16;
      pCtx->pTemp = ( PHB_ITEM * ) hb_xrealloc( pCtx->pTemp, pCtx->nTempSize * sizeof( PHB_ITEM ) );
   }
   return pCtx->pTemp[ pCtx->nTemp++ ] = hb_itemNew( NULL );
}

static PHB_DESERIAL_TASK hb_deserialPush( PHB_DESERIAL_CTX pCtx, int iTask,
                                          PHB_ITEM pItem, PHB_ITEM pMsg,
                                          PHB_ITEM pVal, HB_SIZE nCount )
{
   PHB_DESERIAL_TASK pTask;

   if( pCtx->nTasks == pCtx->nSize )
   {
      pCtx->nSize += pCtx->nSize ? pCtx->nSize >> 1 : 16;
      pCtx->pTasks = ( PHB_DESERIAL_TASK )
               hb_xrealloc( pCtx->pTasks, pCtx->nSize * sizeof( HB_DESERIAL_TASK ) );
   }
   pTask = &pCtx->pTasks[ pCtx->nTasks++ ];
   pTask->iTask = iTask;
   pTask->pItem = pItem;
   pTask->pMsg = pMsg;
   pTask->pVal = pVal;
   pTask->nCount = nCount;
   pTask->nIndex = 0;
   pTask->szClass = pTask->szFunc = NULL;

   return pTask;
}

static void hb_deserializeArray( PHB_DESERIAL_CTX pCtx, PHB_ITEM pItem, HB_SIZE nLen )
{
   hb_arrayNew( pItem, nLen );
   if( nLen )
      hb_deserialPush( pCtx, HB_DESERIAL_ARRAY, pItem, NULL, NULL, nLen );
}

static void hb_deserializeHash( PHB_DESERIAL_CTX pCtx, PHB_ITEM pItem, HB_SIZE nLen )
{
   hb_hashNew( pItem );
   if( nLen )
   {
      hb_hashSetFlags( pItem, HB_HASH_BINARY | HB_HASH_RESORT );
      hb_hashPreallocate( pItem, nLen );
      hb_deserialPush( pCtx, HB_DESERIAL_HASH, pItem, NULL, NULL, nLen );
   }
}

static void hb_deserializeOne( PHB_DESERIAL_CTX pCtx, PHB_ITEM pItem );

static HB_SIZE hb_deserializeRun( PHB_ITEM pItem,
                                  PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                                  const HB_UCHAR * pBuffer, HB_SIZE nOffset,
                                  PHB_REF_LIST pRefList, int iDepth )
{
   HB_DESERIAL_CTX ctx;

   ctx.cdpIn = cdpIn;
   ctx.cdpOut = cdpOut;
   ctx.pBuffer = pBuffer;
   ctx.nOffset = nOffset;
   ctx.pRefList = pRefList;
   ctx.iDepth = iDepth;
   ctx.pTasks = NULL;
   ctx.nTasks = ctx.nSize = 0;
   ctx.pTemp = NULL;
   ctx.nTemp = ctx.nTempSize = 0;

   hb_deserialPush( &ctx, HB_DESERIAL_ITEM, pItem, NULL, NULL, 0 );

   while( ctx.nTasks )
   {
      HB_DESERIAL_TASK task = ctx.pTasks[ --ctx.nTasks ];

      switch( task.iTask )
      {
         case HB_DESERIAL_ITEM:
            hb_deserializeOne( &ctx, task.pItem );
            break;

         case HB_DESERIAL_ARRAY:
            if( task.nIndex < task.nCount )
            {
               PHB_ITEM pNext = hb_arrayGetItemPtr( task.pItem, ++task.nIndex );

               hb_deserialPush( &ctx, HB_DESERIAL_ARRAY, task.pItem, NULL, NULL,
                                task.nCount )->nIndex = task.nIndex;
               if( pNext )
                  hb_deserialPush( &ctx, HB_DESERIAL_ITEM, pNext, NULL, NULL, 0 );
            }
            break;

         case HB_DESERIAL_HASH:
            if( task.nCount )
            {
               PHB_ITEM pKey, pVal;

               hb_deserialPush( &ctx, HB_DESERIAL_HASH, task.pItem, NULL, NULL,
                                task.nCount - 1 );
               if( hb_hashAllocNewPair( task.pItem, &pKey, &pVal ) )
               {
                  hb_deserialPush( &ctx, HB_DESERIAL_ITEM, pVal, NULL, NULL, 0 );
                  hb_deserialPush( &ctx, HB_DESERIAL_ITEM, pKey, NULL, NULL, 0 );
               }
            }
            break;

         case HB_DESERIAL_OBJCLASS:
            hb_objSetClass( task.pItem, task.szClass, task.szFunc );
            break;

         case HB_DESERIAL_HASHFLAGS:
            if( task.nCount & HB_DESERIAL_FLAGS_ADD )
               hb_hashSetFlags( task.pItem, ( int ) ( task.nCount & ~HB_DESERIAL_FLAGS_ADD ) );
            else
            {
               int iHashFlags = ( int ) task.nCount;

               hb_hashClearFlags( task.pItem, HB_HASH_FLAG_MASK );
               if( ( iHashFlags & ( HB_HASH_KEEPORDER | HB_HASH_BINARY ) ) != HB_HASH_BINARY )
                  iHashFlags |= HB_HASH_RESORT;
               hb_hashSetFlags( task.pItem, iHashFlags );
            }
            break;

         case HB_DESERIAL_HASHDEFVAL:
            hb_hashSetDefault( task.pItem, task.pMsg );
            break;

         case HB_DESERIAL_CLEAR:
            hb_itemClear( task.pItem );
            break;

         case HB_DESERIAL_REPEAT:
            if( task.nCount )
            {
               hb_deserialPush( &ctx, HB_DESERIAL_REPEAT, task.pItem, NULL, NULL,
                                task.nCount - 1 );
               hb_deserialPush( &ctx, HB_DESERIAL_ITEM, task.pItem, NULL, NULL, 0 );
            }
            break;

         case HB_DESERIAL_XHBOBJ:
         {
            /* find class handle */
            HB_USHORT uiClass = hb_clsFindClass( hb_itemGetCPtr( task.pItem ), NULL );

            if( uiClass && hb_vmRequestReenter() )
            {
               hb_clsAssociate( uiClass );
               hb_itemMove( task.pItem, hb_stackReturnItem() );
               hb_itemSerialTypedSet( ctx.pRefList, task.pItem, HB_SERIAL_XHB_O );
               hb_deserialPush( &ctx, HB_DESERIAL_XHBEND, task.pItem, NULL, NULL, 0 );
               hb_deserialPush( &ctx, HB_DESERIAL_XHBPAIRS, task.pItem, NULL, NULL, task.nCount );
            }
            else
            {
               hb_itemSerialTypedSet( ctx.pRefList, task.pItem, HB_SERIAL_XHB_O );
               hb_deserialPush( &ctx, HB_DESERIAL_CLEAR, task.pItem, NULL, NULL, 0 );
               hb_deserialPush( &ctx, HB_DESERIAL_REPEAT, task.pItem, NULL, NULL,
                                task.nCount << 1 );
            }
            break;
         }

         case HB_DESERIAL_XHBPAIRS:
            if( task.nCount )
            {
               /* new items for each pair, references can point to them */
               PHB_ITEM pMsg = hb_deserialTemp( &ctx ),
                        pVal = hb_deserialTemp( &ctx );

               hb_deserialPush( &ctx, HB_DESERIAL_XHBPAIRS, task.pItem,
                                NULL, NULL, task.nCount - 1 );
               hb_deserialPush( &ctx, HB_DESERIAL_XHBSEND, task.pItem, pMsg, pVal, 0 );
               hb_deserialPush( &ctx, HB_DESERIAL_ITEM, pVal, NULL, NULL, 0 );
               hb_deserialPush( &ctx, HB_DESERIAL_ITEM, pMsg, NULL, NULL, 0 );
            }
            break;

         case HB_DESERIAL_XHBSEND:
            if( hb_vmRequestQuery() == 0 )
            {
               char szMsg[ HB_SYMBOL_NAME_LEN ];
               hb_snprintf( szMsg, sizeof( szMsg ), "_%s", hb_itemGetCPtr( task.pMsg ) );
               hb_objSendMsg( task.pItem, szMsg, 1, task.pVal );
            }
            break;

         case HB_DESERIAL_XHBEND:
            hb_vmRequestRestore();
            break;

         case HB_DESERIAL_XHBPERSIST:
         {
            HB_SIZE nPad = task.nCount, nLen = nPad - ctx.nOffset;
            HB_USHORT uiClass;
            char * szVal;

            /* get serialized HBPERSISTENT text */
            szVal = hb_cdpnDup( ( const char * ) &ctx.pBuffer[ ctx.nOffset ], &nLen,
                                ctx.cdpIn, ctx.cdpOut );
            ctx.nOffset = nPad;
            /* find class handle */
            uiClass = hb_clsFindClass( hb_itemGetCPtr( task.pItem ), NULL );
            hb_itemPutCLPtr( task.pItem, szVal, nLen );
            if( uiClass && hb_vmRequestReenter() )
            {
               hb_clsAssociate( uiClass );
               hb_vmPushDynSym( hb_dynsymGetCase( "LOADFROMTEXT" ) );
               hb_vmPush( hb_stackReturnItem() );
               hb_vmPush( task.pItem );
               hb_vmPushLogical( HB_TRUE );
               hb_itemMove( task.pItem, hb_stackReturnItem() );
               hb_vmSend( 2 );
               hb_vmRequestRestore();
            }
            else
               hb_itemClear( task.pItem );
            hb_itemSerialTypedSet( ctx.pRefList, task.pItem, HB_SERIAL_XHB_O );
            break;
         }
      }
   }

   if( ctx.pTasks )
      hb_xfree( ctx.pTasks );
   if( ctx.pTemp )
   {
      while( ctx.nTemp )
         hb_itemRelease( ctx.pTemp[ --ctx.nTemp ] );
      hb_xfree( ctx.pTemp );
   }

   return ctx.nOffset;
}

static HB_SIZE hb_deserializeItem( PHB_ITEM pItem,
                                   PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                                   const HB_UCHAR * pBuffer, HB_SIZE nOffset,
                                   PHB_REF_LIST pRefList )
{
   return hb_deserializeRun( pItem, cdpIn, cdpOut, pBuffer, nOffset, pRefList, 0 );
}

/* deserializes one item, nested items are added to the list of tasks */
static void hb_deserializeOne( PHB_DESERIAL_CTX pCtx, PHB_ITEM pItem )
{
   PHB_CODEPAGE cdpIn = pCtx->cdpIn, cdpOut = pCtx->cdpOut;
   const HB_UCHAR * pBuffer = pCtx->pBuffer;
   PHB_REF_LIST pRefList = pCtx->pRefList;
   HB_SIZE nOffset = pCtx->nOffset;
   HB_SIZE nLen, nPad, nSize;
   char * szVal;

   switch( pBuffer[ nOffset++ ] )
   {
      case HB_SERIAL_NIL:
         hb_itemClear( pItem );
         break;

      case HB_SERIAL_TRUE:
         hb_itemPutL( pItem, HB_TRUE );
         break;

      case HB_SERIAL_FALSE:
         hb_itemPutL( pItem, HB_FALSE );
         break;

      case HB_SERIAL_ZERO:
         hb_itemPutNI( pItem, 0 );
         break;

      case HB_SERIAL_INT8:
         hb_itemPutNI( pItem, ( signed char ) pBuffer[ nOffset++ ] );
         break;

      case HB_SERIAL_INT16:
         hb_itemPutNI( pItem, HB_GET_LE_INT16( &pBuffer[ nOffset ] ) );
         nOffset += 2;
         break;

      case HB_SERIAL_INT24:
         hb_itemPutNInt( pItem, HB_GET_LE_INT24( &pBuffer[ nOffset ] ) );
         nOffset += 3;
         break;

      case HB_SERIAL_INT32:
         hb_itemPutNInt( pItem, HB_GET_LE_INT32( &pBuffer[ nOffset ] ) );
         nOffset += 4;
         break;

      case HB_SERIAL_INT64:
         HB_SER_PUT_LE_INT64( pItem, &pBuffer[ nOffset ] );
         nOffset += 8;
         break;

      case HB_SERIAL_INT8NUM:
         hb_itemPutNILen( pItem, ( signed char ) pBuffer[ nOffset ],
                          pBuffer[ nOffset + 1 ] );
         nOffset += 2;
         break;

      case HB_SERIAL_INT16NUM:
         hb_itemPutNILen( pItem, HB_GET_LE_INT16( &pBuffer[ nOffset ] ),
                          pBuffer[ nOffset + 2 ] );
         nOffset += 3;
         break;

      case HB_SERIAL_INT24NUM:
         hb_itemPutNIntLen( pItem, HB_GET_LE_INT24( &pBuffer[ nOffset ] ),
                            pBuffer[ nOffset + 3 ] );
         nOffset += 4;
         break;

      case HB_SERIAL_INT32NUM:
         hb_itemPutNIntLen( pItem, HB_GET_LE_INT32( &pBuffer[ nOffset ] ),
                            pBuffer[ nOffset + 4 ] );
         nOffset += 5;
         break;

      case HB_SERIAL_INT64NUM:
         HB_SER_PUT_LE_INT64LEN( pItem, &pBuffer[ nOffset ],
                                 pBuffer[ nOffset + 8 ] );
         nOffset += 9;
         break;

      case HB_SERIAL_DOUBLE:
         hb_itemPutND( pItem, HB_GET_LE_DOUBLE( &pBuffer[ nOffset ] ) );
         nOffset += 8;
         break;

      case HB_SERIAL_DBLNUM:
         hb_itemPutNDLen( pItem, HB_GET_LE_DOUBLE( &pBuffer[ nOffset ] ),
                          pBuffer[ nOffset + 8 ], pBuffer[ nOffset + 9 ] );
         nOffset += 10;
         break;

      case HB_SERIAL_DATE:
         hb_itemPutDL( pItem, HB_GET_LE_UINT24( &pBuffer[ nOffset ] ) );
         nOffset += 3;
         break;

      case HB_SERIAL_TIMESTAMP:
         hb_itemPutTDT( pItem, HB_GET_LE_UINT32( &pBuffer[ nOffset ] ),
                               HB_GET_LE_UINT32( &pBuffer[ nOffset + 4 ] ) );
         nOffset += 8;
         break;

      case HB_SERIAL_SYMBOL:
         nLen = pBuffer[ nOffset++ ];
         szVal = hb_strndup( ( const char * ) &pBuffer[ nOffset ], nLen );
         hb_itemPutSymbol( pItem, hb_dynsymGetSymbol( szVal ) );
         hb_xfree( szVal );
         nOffset += nLen;
         break;

      case HB_SERIAL_STRNUL:
         hb_itemPutCL( pItem, NULL, 0 );
         break;
      case HB_SERIAL_STRING8:
         nSize = nLen = pBuffer[ nOffset++ ];
         szVal = hb_cdpnDup( ( const char * ) &pBuffer[ nOffset ], &nLen,
                             cdpIn, cdpOut );
         hb_itemPutCLPtr( pItem, szVal, nLen );
         nOffset += nSize;
         break;
      case HB_SERIAL_STRING16:
         nSize = nLen = HB_GET_LE_UINT16( &pBuffer[ nOffset ] );
         nOffset += 2;
         szVal = hb_cdpnDup( ( const char * ) &pBuffer[ nOffset ], &nLen,
                             cdpIn, cdpOut );
         hb_itemPutCLPtr( pItem, szVal, nLen );
         nOffset += nSize;
         break;
      case HB_SERIAL_STRING32:
         nSize = nLen = HB_GET_LE_UINT32( &pBuffer[ nOffset ] );
         nOffset += 4;
         szVal = hb_cdpnDup( ( const char * ) &pBuffer[ nOffset ], &nLen,
                             cdpIn, cdpOut );
         hb_itemPutCLPtr( pItem, szVal, nLen );
         nOffset += nSize;
         break;
      case HB_SERIAL_STRPAD8:
         nSize = pBuffer[ nOffset++ ];
         nPad = pBuffer[ nOffset++ ];
         nLen = hb_cdpnDupLen( ( const char * ) &pBuffer[ nOffset ], nSize,
                                cdpIn, cdpOut );
         szVal = ( char * ) hb_xgrab( nLen + nPad + 1 );
         hb_cdpnDup2( ( const char * ) &pBuffer[ nOffset ], nSize,
                      szVal, &nLen, cdpIn, cdpOut );
         memset( szVal + nLen, ' ', nPad );
         hb_itemPutCLPtr( pItem, szVal, nLen + nPad );
         nOffset += nSize;
         break;
      case HB_SERIAL_STRPAD16:
         nSize = HB_GET_LE_UINT16( &pBuffer[ nOffset ] );
         nOffset += 2;
         nPad = HB_GET_LE_UINT16( &pBuffer[ nOffset ] );
         nOffset += 2;
         nLen = hb_cdpnDupLen( ( const char * ) &pBuffer[ nOffset ], nSize,
                                cdpIn, cdpOut );
         szVal = ( char * ) hb_xgrab( nLen + nPad + 1 );
         hb_cdpnDup2( ( const char * ) &pBuffer[ nOffset ], nSize,
                      szVal, &nLen, cdpIn, cdpOut );
         memset( szVal + nLen, ' ', nPad );
         hb_itemPutCLPtr( pItem, szVal, nLen + nPad );
         nOffset += nSize;
         break;
      case HB_SERIAL_STRPAD32:
         nSize = HB_GET_LE_UINT32( &pBuffer[ nOffset ] );
         nOffset += 4;
         nPad = HB_GET_LE_UINT32( &pBuffer[ nOffset ] );
         nOffset += 4;
         nLen = hb_cdpnDupLen( ( const char * ) &pBuffer[ nOffset ], nSize,
                                cdpIn, cdpOut );
         szVal = ( char * ) hb_xgrab( nLen + nPad + 1 );
         hb_cdpnDup2( ( const char * ) &pBuffer[ nOffset ], nSize,
                      szVal, &nLen, cdpIn, cdpOut );
         hb_xmemset( szVal + nLen, ' ', nPad );
         hb_itemPutCLPtr( pItem, szVal, nLen + nPad );
         nOffset += nSize;
         break;

      case HB_SERIAL_ARRAYREF8:
         hb_itemSerialOffsetSet( pRefList, pItem, nOffset - 1 );
         /* fallthrough */
      case HB_SERIAL_ARRAY8:
         nLen = pBuffer[ nOffset++ ];
         hb_deserializeArray( pCtx, pItem, nLen );
         break;
      case HB_SERIAL_ARRAYREF16:
         hb_itemSerialOffsetSet( pRefList, pItem, nOffset - 1 );
         /* fallthrough */
      case HB_SERIAL_ARRAY16:
         nLen = HB_GET_LE_UINT16( &pBuffer[ nOffset ] );
         nOffset += 2;
         hb_deserializeArray( pCtx, pItem, nLen );
         break;
      case HB_SERIAL_ARRAYREF32:
         hb_itemSerialOffsetSet( pRefList, pItem, nOffset - 1 );
         /* fallthrough */
      case HB_SERIAL_ARRAY32:
         nLen = HB_GET_LE_UINT32( &pBuffer[ nOffset ] );
         nOffset += 4;
         hb_deserializeArray( pCtx, pItem, nLen );
         break;

      case HB_SERIAL_HASHREF8:
         hb_itemSerialOffsetSet( pRefList, pItem, nOffset - 1 );
         /* fallthrough */
      case HB_SERIAL_HASH8:
         nLen = pBuffer[ nOffset++ ];
         hb_deserializeHash( pCtx, pItem, nLen );
         break;
      case HB_SERIAL_HASHREF16:
         hb_itemSerialOffsetSet( pRefList, pItem, nOffset - 1 );
         /* fallthrough */
      case HB_SERIAL_HASH16:
         nLen = HB_GET_LE_UINT16( &pBuffer[ nOffset ] );
         nOffset += 2;
         hb_deserializeHash( pCtx, pItem, nLen );
         break;
      case HB_SERIAL_HASHREF32:
         hb_itemSerialOffsetSet( pRefList, pItem, nOffset - 1 );
         /* fallthrough */
      case HB_SERIAL_HASH32:
         nLen = HB_GET_LE_UINT32( &pBuffer[ nOffset ] );
         nOffset += 4;
         hb_deserializeHash( pCtx, pItem, nLen );
         break;

      case HB_SERIAL_REF:
         hb_itemSerialOffsetGet( pRefList, pItem,
                                 HB_GET_LE_UINT32( &pBuffer[ nOffset ] ) );
         nOffset += 4;
         break;

      case HB_SERIAL_OBJ:
      {
         const char * szClass, * szFunc;
         szClass = ( const char * ) &pBuffer[ nOffset ];
         nLen = strlen( szClass );
         szFunc = szClass + nLen + 1;
         nOffset += nLen + strlen( szFunc ) + 2;
         /* the class is set after the array is deserialized */
         hb_deserialPush( pCtx, HB_DESERIAL_OBJCLASS, pItem, NULL, NULL, 0 )->szClass = szClass;
         pCtx->pTasks[ pCtx->nTasks - 1 ].szFunc = szFunc;
         hb_deserialPush( pCtx, HB_DESERIAL_ITEM, pItem, NULL, NULL, 0 );
         break;
      }

      case HB_SERIAL_HASHFLAGS:
      {
         int iHashFlags = HB_GET_LE_UINT16( &pBuffer[ nOffset ] );
         nOffset += 2;
         /* flags are set after the hash is deserialized */
         hb_deserialPush( pCtx, HB_DESERIAL_HASHFLAGS, pItem, NULL, NULL, ( HB_SIZE ) iHashFlags );
         hb_deserialPush( pCtx, HB_DESERIAL_ITEM, pItem, NULL, NULL, 0 );
         break;
      }

      case HB_SERIAL_HASHDEFVAL:
      {
         PHB_ITEM pDefVal = hb_deserialTemp( pCtx );
         /* default value, then the hash, then the default value is set */
         hb_deserialPush( pCtx, HB_DESERIAL_HASHDEFVAL, pItem, pDefVal, NULL, 0 );
         hb_deserialPush( pCtx, HB_DESERIAL_ITEM, pItem, NULL, NULL, 0 );
         hb_deserialPush( pCtx, HB_DESERIAL_ITEM, pDefVal, NULL, NULL, 0 );
         break;
      }

      case HB_SERIAL_ZCOMPRESS:
         nSize = HB_GET_LE_UINT32( &pBuffer[ nOffset ] );
         nOffset += 4;
         nLen = HB_GET_LE_UINT32( &pBuffer[ nOffset ] );
         nOffset += 4;
         szVal = ( char * ) hb_xgrab( nLen + 1 );
         switch( hb_zlibUncompress( szVal, &nLen,
                                    ( const char * ) &pBuffer[ nOffset ], nSize ) )
         {
            case HB_ZLIB_RES_OK:
            {
               HB_REF_LIST refListZ;

               hb_itemSerialRefListInit( &refListZ );
               pBuffer = ( const HB_UCHAR * ) szVal;
               /* compressed data inside compressed data is decoded by
                  recursive call, its depth is limited */
               if( pCtx->iDepth < HB_DESERIAL_ZDEPTH_MAX &&
                   hb_deserializeTest( &pBuffer, &nLen, 0, &refListZ ) )
                  hb_deserializeRun( pItem, cdpIn, cdpOut, ( const HB_UCHAR * ) szVal, 0,
                                     &refListZ, pCtx->iDepth + 1 );
               else
                  hb_itemClear( pItem );
               hb_itemSerialRefListFree( &refListZ );
               pBuffer = pCtx->pBuffer;
               break;
            }
            case HB_ZLIB_RES_UNSUPPORTED:
               if( hb_vmRequestQuery() == 0 )
               {
                  hb_itemPutCLPtr( pItem, szVal, nLen );
                  hb_errRT_BASE_Ext1( EG_ARG, 3016, NULL, HB_ERR_FUNCNAME, 0, EF_CANDEFAULT, 1, pItem );
                  szVal = NULL;
               }
               /* fallthrough */

            default:
               hb_itemClear( pItem );
         }

         if( szVal )
            hb_xfree( szVal );
         nOffset += nSize;
         break;

      /* xHarbour types */
      case HB_SERIAL_XHB_C:
         nSize = nLen = HB_SER_GET_BE_SIZE( &pBuffer[ nOffset ] );
         nOffset += 8;
         szVal = hb_cdpnDup( ( const char * ) &pBuffer[ nOffset ], &nLen,
                             cdpIn, cdpOut );
         hb_itemPutCLPtr( pItem, szVal, nLen );
         nOffset += nSize;
         break;
      case HB_SERIAL_XHB_L:
         hb_itemPutL( pItem, pBuffer[ nOffset++ ] == 'T' );
         break;
      case HB_SERIAL_XHB_N:
         switch( pBuffer[ nOffset++ ] )
         {
            case 'I':
               hb_itemPutNI( pItem, HB_SER_GET_BE_INT( &pBuffer[ nOffset ] ) );
               break;
            case 'L':
               hb_itemPutNL( pItem, HB_SER_GET_BE_LONG( &pBuffer[ nOffset ] ) );
               break;
            case 'X':
               HB_SER_PUT_BE_INT64( pItem, &pBuffer[ nOffset ] );
               /* this is workaround for bug in xHarbour serialization code */
               nOffset += 10;
               break;
            case 'D':
               hb_itemPutND( pItem, HB_GET_LE_DOUBLE( &pBuffer[ nOffset ] ) );
               break;
            default:
               hb_itemClear( pItem );
               break;
         }
         nOffset += 8;
         break;
      case HB_SERIAL_XHB_D:
         hb_itemPutDL( pItem, HB_SER_GET_BE_LONG( &pBuffer[ nOffset ] ) );
         nOffset += 8;
         break;
      case HB_SERIAL_XHB_T:
         hb_itemPutTD( pItem, HB_GET_LE_DOUBLE( &pBuffer[ nOffset ] ) );
         nOffset += 8;
         break;
      case HB_SERIAL_XHB_Z:
         hb_itemClear( pItem );
         break;
      case HB_SERIAL_XHB_A:
         nLen = HB_SER_GET_BE_SIZE( &pBuffer[ nOffset ] );
         hb_itemSerialTypedSet( pRefList, pItem, HB_SERIAL_XHB_A );
         nOffset += 8;
         hb_deserializeArray( pCtx, pItem, nLen );
         break;
      case HB_SERIAL_XHB_B:
         /* we do not support xHarbour codeblock deserialization: HB_RestoreBlock( pItem ),
            the item is deserialized and cleared */
         hb_deserialPush( pCtx, HB_DESERIAL_CLEAR, pItem, NULL, NULL, 0 );
         hb_deserialPush( pCtx, HB_DESERIAL_ITEM, pItem, NULL, NULL, 0 );
         break;
      case HB_SERIAL_XHB_H:
         nLen = HB_SER_GET_BE_SIZE( &pBuffer[ nOffset ] );
         hb_itemSerialTypedSet( pRefList, pItem, HB_SERIAL_XHB_H );
         nOffset += 8;
         hb_deserialPush( pCtx, HB_DESERIAL_HASHFLAGS, pItem, NULL, NULL,
                          ( HB_SIZE ) ( HB_HASH_KEEPORDER | HB_HASH_RESORT | HB_DESERIAL_FLAGS_ADD ) );
         hb_deserializeHash( pCtx, pItem, nLen );
         break;
      case HB_SERIAL_XHB_O:
         nLen = HB_SER_GET_BE_SIZE( &pBuffer[ nOffset ] );
         nOffset += 8;
         /* deserialize :className, then the object is created */
         hb_deserialPush( pCtx, HB_DESERIAL_XHBOBJ, pItem, NULL, NULL, nLen );
         hb_deserialPush( pCtx, HB_DESERIAL_ITEM, pItem, NULL, NULL, 0 );
         break;
      case HB_SERIAL_XHB_Q:
         nPad = HB_SER_GET_BE_SIZE( &pBuffer[ nOffset ] ) + nOffset + 8;
         nOffset += 8;
         /* deserialize :className, then HBPERSISTENT text is loaded */
         hb_deserialPush( pCtx, HB_DESERIAL_XHBPERSIST, pItem, NULL, NULL, nPad );
         hb_deserialPush( pCtx, HB_DESERIAL_ITEM, pItem, NULL, NULL, 0 );
         break;
      case HB_SERIAL_XHB_R:
         hb_itemSerialTypedGet( pRefList, pItem, pBuffer[ nOffset ],
                     HB_SER_GET_BE_SIZE( &pBuffer[ nOffset + 1 ] ) );
         nOffset += 9;
         break;

      default:
         hb_itemClear( pItem );
         break;
   }

   pCtx->nOffset = nOffset;
}

/*
 * public API functions
 */
char * hb_itemSerializeCP( PHB_ITEM pItem, int iFlags,
                           PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut,
                           HB_SIZE * pnSize )
{
   HB_REF_LIST refList;
   HB_UCHAR * pBuffer;
   HB_SIZE nSize;

   hb_itemSerialRefListInit( &refList );
   nSize = hb_itemSerialSize( pItem, iFlags, cdpIn, cdpOut, &refList, 0 );
   pBuffer = ( HB_UCHAR * ) hb_xgrab( nSize + 1 );
   hb_itemSerialUnusedFree( &refList );
   hb_serializeItem( pItem, iFlags, cdpIn, cdpOut, pBuffer, 0, &refList );
   hb_itemSerialRefListFree( &refList );

   if( ( iFlags & HB_SERIALIZE_COMPRESS ) != 0 && nSize > 20 )
   {
      HB_SIZE nDest = hb_zlibCompressBound( nSize );
      if( nDest > 0 )
      {
         char * pDest = ( char * ) hb_xgrab( nDest );
         if( hb_zlibCompress( pDest, &nDest, ( const char * ) pBuffer, nSize,
                           HB_ZLIB_COMPRESSION_DEFAULT ) == HB_ZLIB_RES_OK )
         {
            if( nDest + 9 < nSize )
            {
               pBuffer[ 0 ] = HB_SERIAL_ZCOMPRESS;
               HB_PUT_LE_UINT32( &pBuffer[ 1 ], nDest );
               HB_PUT_LE_UINT32( &pBuffer[ 5 ], nSize );
               memcpy( &pBuffer[ 9 ], pDest, nDest );
               nSize = nDest + 9;
               pBuffer = ( HB_UCHAR * ) hb_xrealloc( pBuffer, nSize + 1 );
            }
         }
         hb_xfree( pDest );
      }
   }

   pBuffer[ nSize ] = '\0';
   if( pnSize )
      *pnSize = nSize;

   return ( char * ) pBuffer;
}

char * hb_itemSerialize( PHB_ITEM pItem, int iFlags, HB_SIZE *pnSize )
{
   return hb_itemSerializeCP( pItem, iFlags, NULL, NULL, pnSize );
}

PHB_ITEM hb_itemDeserializeCP( const char ** pBufferPtr, HB_SIZE * pnSize,
                               PHB_CODEPAGE cdpIn, PHB_CODEPAGE cdpOut )
{
   const HB_UCHAR * pBuffer = ( const HB_UCHAR * ) *pBufferPtr;
   PHB_ITEM pItem = NULL;
   HB_REF_LIST refList;

   hb_itemSerialRefListInit( &refList );
   if( ! pnSize || hb_deserializeTest( ( const HB_UCHAR ** ) pBufferPtr, pnSize, 0, &refList ) )
   {
      pItem = hb_itemNew( NULL );
      hb_deserializeItem( pItem, cdpIn, cdpOut, pBuffer, 0, &refList );
   }
   hb_itemSerialRefListFree( &refList );

   return pItem;
}

PHB_ITEM hb_itemDeserialize( const char ** pBufferPtr, HB_SIZE * pnSize )
{
   return hb_itemDeserializeCP( pBufferPtr, pnSize, NULL, NULL );
}

HB_FUNC( HB_SERIALIZE )
{
   PHB_ITEM pItem = hb_param( 1, HB_IT_ANY );

   if( pItem )
   {
      PHB_CODEPAGE cdpIn, cdpOut;
      const char * pszCdpIn, * pszCdpOut;
      char * pBuffer;
      HB_SIZE nSize;
      int iFlags;

      pszCdpIn = hb_parc( 3 );
      pszCdpOut = hb_parc( 4 );

      cdpIn = pszCdpIn ? hb_cdpFindExt( pszCdpIn ) : hb_vmCDP();
      cdpOut = pszCdpOut ? hb_cdpFindExt( pszCdpOut ) : hb_vmCDP();

      if( HB_ISNUM( 2 ) )
         iFlags = hb_parni( 2 );
      else
         iFlags = hb_parl( 2 ) ? HB_SERIALIZE_NUMSIZE : 0;

      pBuffer = hb_itemSerializeCP( pItem, iFlags, cdpIn, cdpOut, &nSize );
      hb_retclen_buffer( pBuffer, nSize );
   }
}

HB_FUNC( HB_DESERIALIZE )
{
   PHB_ITEM pParam = hb_param( 1, HB_IT_BYREF );
   HB_SIZE nSize = hb_parclen( 1 );

   if( nSize )
   {
      PHB_ITEM pItem;
      PHB_CODEPAGE cdpIn, cdpOut;
      const char * pBuffer = hb_parc( 1 );
      const char * pszCdpIn = hb_parc( 2 ),
                 * pszCdpOut = hb_parc( 3 );

      cdpIn = pszCdpIn ? hb_cdpFindExt( pszCdpIn ) : hb_vmCDP();
      cdpOut = pszCdpOut ? hb_cdpFindExt( pszCdpOut ) : hb_vmCDP();

      pItem = hb_itemDeserializeCP( &pBuffer, &nSize, cdpIn, cdpOut );
      if( pItem )
      {
         hb_itemReturn( pItem );
         if( pParam )
         {
            hb_itemPutCL( pItem, pBuffer, nSize );
            hb_itemMove( pParam, pItem );
         }
         hb_itemRelease( pItem );
      }
      else if( pParam )
         hb_itemClear( pParam );
   }
   else if( pParam )
      hb_itemClear( pParam );
}
