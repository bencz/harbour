/*
 * Regression tests for hash items
 *
 * Copyright 2026 Alexandre Bencz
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


#include "rt_main.ch"

/* Don't change the position of this #include. */
#include "rt_vars.ch"

#include "hbhash.ch"
#include "hbserial.ch"

PROCEDURE Main_HASH()

   /* literals, length, duplicated keys */
   HBTEST HDump( { => } )                                IS ""
   HBTEST HDump( { "b" => 1, "a" => 2, 3 => "c" } )      IS '"b"=1,"a"=2,3=c'
   HBTEST Len( { "b" => 1, "a" => 2, 3 => "c" } )        IS 3
   HBTEST HDump( { 1 => "a", 1.0 => "b", 1.5 => "c" } )  IS "1=b,1.5=c"
   HBTEST HDump( hb_Hash( "x", 1, "y", 2, "x", 3 ) )     IS '"x"=3,"y"=2'

   /* insertion order (HB_HKEEPORDER is the default) */
   HBTEST THOrder()                                      IS '"z"=4,"a"=2,5=3/"a"=2,5=3,"z"=5'
   HBTEST THSorted()                                     IS '1=n1,1.5=n2,2=n3,d20200101=d,"a"=a,"b"=b'
   HBTEST THOrderToggle()                                IS '.T./2=4,10=3,"a"=2,"b"=1/.F./2=4,10=3,"a"=2,"b"=1,"0"=5'
   HBTEST THSort()                                       IS '1=3,"a"=2,"b"=1/1=3,"a"=2,"b"=1,"0"=4'

   /* key equivalence */
   HBTEST THEquiv()                                      IS "1=b/0=nz/d20200101=t,t20200101000001000=t1/4"
   HBTEST THStrKeys()                                    IS '"a"=1,"A"=2,"a "=3,""=4,"'+ Chr( 0 ) + '"=5/5'
   HBTEST THPtrKeys()                                    IS "3/4/2/NPDC"
   HBTEST THNaNKey()                                     IS "3/a/b/x/.T./1=a,2=b,NaN=x"
#ifdef __INT64BIT__
   HBTEST THBigIntKey()                                  IS "2/a/b/.F./.T."
#endif

   /* positional access */
   HBTEST THPos()                                        IS 'b/3/10/{b,2}/3/0/"a"=10,"c"=3'
   HBTEST THPosErr( {| h | hb_HKeyAt( h, 4 ) } )         IS "BASE/1187"
   HBTEST THPosErr( {| h | hb_HKeyAt( h, 0 ) } )         IS "BASE/1187"
   HBTEST THPosErr( {| h | hb_HValueAt( h, 4 ) } )       IS "BASE/1187"
   HBTEST THPosErr( {| h | hb_HPairAt( h, 9 ) } )        IS "BASE/1187"
   HBTEST THPosErr( {| h | hb_HDelAt( h, -1 ) } )        IS "BASE/1187"

   /* deletion */
   HBTEST THDel()                                        IS '"b"=2,"c"=3,"d"=4/"b"=2,"c"=3/"c"=3//0/"x"=1'
   HBTEST THDelMany( 10000 )                             IS "5000/OK/OK/10000/OK"

   /* FOR EACH */
   HBTEST THForEach()                                    IS "a1:1,b2:2,c3:3/c3,b2,a1/{2,4,6}"
   HBTEST THForEachDel()                                 IS "1,3,5/2=2,4=4,6=6"
   HBTEST THForEachNested()                              IS "1:2,2:4,3:6/{4,6,8}"
   HBTEST THForEachAdd()                                 IS "100/100/OK"
   HBTEST THForEachDelAt()                               IS "1,3,5/2=2,4=4,6=6"

   /* scanning and searching */
   HBTEST THScan()                                       IS "2/3/4/5/6/3/0/0/1/0/0"
   HBTEST THHasKeySoft( .F. )                            IS ".F.2/.F.0/.F.3/.T.2"
   HBTEST THHasKeySoft( .T. )                            IS ".F.3/.F.2/.F.0/.F.1/.T.3"
   HBTEST THIn()                                         IS ".T./.T./.F./.T./.F."

   /* case sensitivity and binary flags */
   HBTEST THCase()                                       IS '.T./.F./.T./.T./"Abc"=2/.F./.F./2'
   HBTEST THBinary()                                     IS ".T./.T./.F./.T./.F."
   HBTEST THCaseDup()                                    IS '3/"Abc"=1,"aBC"=2,"ABC"=3/.T./.T./1,2,3'

   /* autoadd and default values */
   HBTEST THAutoAdd()                                    IS "2/BASE/1132/0/1/0/BASE/1133"
   HBTEST THDefault()                                    IS "def/0/5/5/1/{}"
   HBTEST THGetRef()                                     IS ".T./1/.F./NIL"
   HBTEST THByRef()                                      IS "2/BASE/1132/1"
   HBTEST THByRefAdd()                                   IS '5/102/"n"=1,"new"=5'
   HBTEST THSelfDefault()                                IS "2/BASE/1132/0"

   /* invalid keys */
   HBTEST THBadKey( {| h, k | h[ k ] := 1 }, NIL )      IS "BASE/1069"
   HBTEST THBadKey( {| h, k | h[ k ] := 1 }, .T. )      IS "BASE/1069"
   HBTEST THBadKey( {| h, k | h[ k ] := 1 }, {} )       IS "BASE/1069"
   HBTEST THBadKey( {| h | h[ "nokey" ] } )              IS "BASE/1132"
   HBTEST THBadKey( {|| hb_Hash( 1 ) } )                 IS "BASE/1131"
   HBTEST THBadKey( {|| hb_Hash( NIL, 1 ) } )            IS "BASE/1133"

   /* whole hash operations */
   HBTEST THKeysValues()                                 IS '{c,a,1}/{1,2,3}/{c,a,1}/{1,2,3}'
   HBTEST THFillClear()                                  IS '"a"=0,"b"=0/0/"c"=1'
   HBTEST THClone()                                      IS "1/2/.T./.F./.T."
   HBTEST THCopy()                                       IS '"x"=0,"a"=1,"b"=2,"c"=3/"b"=2,"c"=3'
   HBTEST THMerge( HB_HMERGE_UNION )                     IS '"a"=1,"b"=3,"c"=4'
   HBTEST THMerge( HB_HMERGE_INTERSECT )                 IS '"b"=3'
   HBTEST THMerge( HB_HMERGE_DIFFERENCE )                IS '"a"=1,"c"=4'
   HBTEST THMerge( HB_HMERGE_REMOVE )                    IS '"a"=1'
   HBTEST THMerge( {| k | k == "c" } )                   IS '"a"=1,"b"=2,"c"=4'
   HBTEST THEval()                                       IS "6/5/a1b2c3"
   HBTEST THAllocate()                                   IS '"a"=1,"b"=2/"a"=1,"b"=2,"c"=3'

   /* serialization and JSON keep order and flags */
   HBTEST THSerial()                                     IS "OK/OK/OK/OK/OK"
   HBTEST THJson()                                       IS '{"b":1,"a":{"y":2,"x":3}}/"z"=3,"y"=2'

   /* corrupted serialized data: duplicated and wrong keys */
   HBTEST THBadSerial( .T., .F. )                        IS '4/"kk1"=2,"kk3"=3,"kk4"=4,"kk5"=5/{kk1,kk3,kk4,kk5}'
   HBTEST THBadSerial( .F., .F. )                        IS '4/"kk1"=2,"kk3"=3,"kk4"=4,"kk5"=5/{kk1,kk3,kk4,kk5}'
   HBTEST THBadSerial( .T., .T. )                        IS '4/"kk1"=1,"kk3"=3,"kk4"=4,"kk5"=5/{kk1,kk3,kk4,kk5}'
   HBTEST THBadSerial( .F., .T. )                        IS '4/"kk1"=1,"kk3"=3,"kk4"=4,"kk5"=5/{kk1,kk3,kk4,kk5}'

   /* GC with cyclic references */
   HBTEST THGC()                                         IS "OK"

   /* nested hashes and arrays, shared and cyclic parts */
   HBTEST THNested()                                     IS "JOAO/A/123/2/5/y/3/133/3/6/200/S/9/3/deep/total 54"
   HBTEST THNestedArray()                                IS "2/26/1/x"
   HBTEST THShared()                                     IS "MARIA/MARIA/A/0/ANA/B/5"
   HBTEST THCloneCycles()                                IS ".F./.T./.T./.T./.F./.T./.F."
   HBTEST THAClone()                                     IS ".T./.F./.T./.T."
   HBTEST THDeep( 500 )                                  IS "clone 500/copia/fundo/serial 500/json 500/free"
   HBTEST THDeepClone( 100000 )                          IS "100000/fundo/.T./.F./.T./.F."
   HBTEST THDeepSerial( 100000 )                         IS "100000/100000/A100000/A100000"
   HBTEST THDeepJson( 100000 )                           IS "100000/NIL/200001/600001/0"
   HBTEST THDeepValToExp( 100000 )                       IS "OK/OK/.T."
   HBTEST THSerialBadLen()                               IS "UU"
   HBTEST THSerialCycle()                                IS '{"a"=>1, "self"=>NIL, "arr"=>{1, NIL, "x"}}/.T./.T.'
   HBTEST THDeepRelease( 100000 )                        IS "OK/2/0/OK/OK"
   HBTEST THWide( 2000 )                                 IS "2668667000/4/.T./.F."
   HBTEST THGCMixed( 20000 )                             IS "13334/OK"
   HBTEST THCompound()                                   IS "BASE/1132/1/2/3/12/BASE/1132"
   HBTEST THBadLiteral()                                 IS "BASE/1133/3"
   HBTEST THStatic()                                     IS "1/2/1/2"

   /* sizes around internal limits: linear scan, index widths */
   HBTEST THSizes( .T. )                                 IS ""
   HBTEST THSizes( .F. )                                 IS ""
   HBTEST THBigSizes()                                   IS "OK/OK/35000/OK"
   HBTEST THFrontDelete( 3000 )                          IS "OK"

   /* codeblocks which change the hash they walk */
   HBTEST THMergeBlock()                                 IS '"a"=1,"b"=2,"c"=3/"a"=1,"c"=3/"a"=1/"a"=1:101'
   HBTEST THEvalChange()                                 IS "abd/3/0/0"

   /* keys of all types used with hashes of different kinds */
   HBTEST THKeyMatrix( 1 ) IS ;
      "1,.T.,1,1 E1132,.F.,0,d 3,.T.,3,3 E1132,.F.,0,d E1132,.F.,0,d 2,.T.,2,2 4,.T.,4,4 4,.T.,4,4 7,.T.,7,7 7,.T.,7,7 5,.T.,5,5 E1132,.F.,0,d E1132,.F.,0,d 6,.T.,6,6 E1132,.F.,0,d E1068,E1123,E1123,E1123 E1068,E1123,E1123,E1123 E1068,E1123,E1123,E1123"
   HBTEST THKeyMatrix( 2 ) IS ;
      "1,.T.,1,1 1,.T.,1,1 3,.T.,3,3 E1132,.F.,0,d E1132,.F.,0,d 2,.T.,2,2 4,.T.,4,4 4,.T.,4,4 7,.T.,7,7 7,.T.,7,7 5,.T.,5,5 E1132,.F.,0,d E1132,.F.,0,d 6,.T.,6,6 E1132,.F.,0,d E1068,E1123,E1123,E1123 E1068,E1123,E1123,E1123 E1068,E1123,E1123,E1123"
   HBTEST THKeyMatrix( 3 ) IS ;
      "E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1132,.F.,0,d E1068,E1123,E1123,E1123 E1068,E1123,E1123,E1123 E1068,E1123,E1123,E1123"

   /* random operations compared with a model kept in arrays */
   HBTEST THRandom( 1, 4000 )                            IS "OK"
   HBTEST THRandom( 2, 4000 )                            IS "OK"
   HBTEST THRandom( 3, 4000 )                            IS "OK"

   RETURN

/* helpers */

STATIC FUNCTION K2S( xKey )

   SWITCH ValType( xKey )
   CASE "C" ; RETURN '"' + xKey + '"'
   CASE "N" ; RETURN hb_ntos( xKey )
   CASE "D" ; RETURN "d" + DToS( xKey )
   CASE "T" ; RETURN "t" + hb_TToS( xKey )
   CASE "P" ; RETURN "P"
   ENDSWITCH

   RETURN "?" + ValType( xKey )

STATIC FUNCTION V2S( xValue )

   LOCAL cResult, x

   SWITCH ValType( xValue )
   CASE "C" ; RETURN xValue
   CASE "N" ; RETURN hb_ntos( xValue )
   CASE "L" ; RETURN iif( xValue, ".T.", ".F." )
   CASE "D" ; RETURN DToS( xValue )
   CASE "U" ; RETURN "NIL"
   CASE "H" ; RETURN "H" + hb_ntos( Len( xValue ) )
   CASE "A"
      cResult := ""
      FOR EACH x IN xValue
         cResult += iif( x:__enumIsFirst(), "", "," ) + V2S( x )
      NEXT
      RETURN "{" + cResult + "}"
   ENDSWITCH

   RETURN "?" + ValType( xValue )

/* dumps the hash using positional access */
STATIC FUNCTION HDump( h )

   LOCAL cResult := "", n

   FOR n := 1 TO Len( h )
      cResult += iif( n == 1, "", "," ) + ;
                 K2S( hb_HKeyAt( h, n ) ) + "=" + V2S( hb_HValueAt( h, n ) )
   NEXT

   RETURN cResult

STATIC FUNCTION ErrStr( oError )
   RETURN oError:subSystem + "/" + hb_ntos( oError:subCode )

/* tests */

STATIC FUNCTION THOrder()

   LOCAL h := { => }, cResult

   h[ "z" ] := 1
   h[ "a" ] := 2
   h[ 5 ] := 3
   h[ "z" ] := 4
   cResult := HDump( h )
   hb_HDel( h, "z" )
   h[ "z" ] := 5

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THSorted()

   LOCAL h := { => }

   hb_HKeepOrder( h, .F. )
   h[ "b" ] := "b"
   h[ 2 ] := "n3"
   h[ "a" ] := "a"
   h[ 0d20200101 ] := "d"
   h[ 1.5 ] := "n2"
   h[ 1 ] := "n1"

   RETURN HDump( h )

STATIC FUNCTION THOrderToggle()

   LOCAL h := { "b" => 1, "a" => 2, 10 => 3, 2 => 4 }, cResult

   cResult := V2S( hb_HKeepOrder( h, .F. ) ) + "/" + HDump( h )
   cResult += "/" + V2S( hb_HKeepOrder( h, .T. ) )
   h[ "0" ] := 5

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THSort()

   LOCAL h := { "b" => 1, "a" => 2, 1 => 3 }, cResult

   cResult := HDump( hb_HSort( h ) )
   h[ "0" ] := 4

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THEquiv()

   LOCAL h := { => }, cResult, nZero := 0.0

   h[ 1 ] := "a"
   h[ 1.0 ] := "b"
   cResult := HDump( h )

   h := { => }
   nZero := -nZero
   h[ 0 ] := "z"
   h[ nZero ] := "nz"
   cResult += "/" + HDump( h )

   h := { => }
   h[ 0d20200101 ] := "d"
   h[ hb_SToT( "20200101000000" ) ] := "t"
   h[ hb_SToT( "20200101000001" ) ] := "t1"
   cResult += "/" + HDump( h )

   h := { => }
   h[ 1 ] := 1
   h[ 2.5 ] := 2
   h[ 10000000000 ] := 3        /* double in builds without 64-bit integers */
   h[ -7 ] := 4
   h[ 1.0 ] := 5
   h[ -7.0 ] := 6
   cResult += "/" + hb_ntos( Len( h ) )

   RETURN cResult

STATIC FUNCTION THStrKeys()

   LOCAL h := { => }

   h[ "a" ] := 1
   h[ "A" ] := 2
   h[ "a " ] := 3
   h[ "" ] := 4
   h[ Chr( 0 ) ] := 5
   h[ "a" ] := 1

   RETURN HDump( h ) + "/" + hb_ntos( Len( h ) )

/* NaN is equal only to NaN, before it was equal to any number */
STATIC FUNCTION THNaNKey()

   LOCAL h := { 1 => "a", 2 => "b" }, nNaN := Log( -1 ) - Log( -1 ), cResult, n

   h[ nNaN ] := "x"
   cResult := hb_ntos( Len( h ) ) + "/" + h[ 1 ] + "/" + h[ 2 ] + "/" + h[ nNaN ]
   cResult += "/" + V2S( hb_HHasKey( h, Log( -1 ) - Log( -1 ) ) ) + "/"
   FOR n := 1 TO Len( h )
      cResult += iif( n == 1, "", "," ) + ;
                 iif( hb_HKeyAt( h, n ) == hb_HKeyAt( h, n ), hb_ntos( hb_HKeyAt( h, n ) ), "NaN" ) + ;
                 "=" + hb_HValueAt( h, n )
   NEXT

   RETURN cResult

/* integer and double keys are equal only when they have exactly the same
   value, 2^53 + 1 converted to double gives 2^53 */
#ifdef __INT64BIT__

STATIC FUNCTION THBigIntKey()

   LOCAL h := { => }, nInt := 1, nDbl, n

   FOR n := 1 TO 53
      nInt := nInt * 2
   NEXT
   nDbl := nInt + 0.5 - 0.5      /* 2^53 as double */
   nInt++
   h[ nInt ] := "a"
   h[ nDbl ] := "b"

   RETURN hb_ntos( Len( h ) ) + "/" + h[ nInt ] + "/" + h[ nInt - 1 ] + "/" + ;
          V2S( hb_HHasKey( h, nInt + 1 ) ) + "/" + V2S( hb_HHasKey( h, nDbl ) )

#endif

STATIC FUNCTION THPtrKeys()

   LOCAL h := { => }, p1 := hb_mutexCreate(), p2 := hb_mutexCreate(), cResult, xKey

   h[ p1 ] := 1
   h[ p2 ] := 2
   h[ "x" ] := 3
   h[ p1 ] := 4
   cResult := hb_ntos( Len( h ) ) + "/" + hb_ntos( h[ p1 ] ) + "/" + hb_ntos( h[ p2 ] )

   h := { => }
   hb_HKeepOrder( h, .F. )
   h[ "s" ] := 1
   h[ p1 ] := 2
   h[ 0d20200101 ] := 3
   h[ 5 ] := 4
   cResult += "/"
   FOR EACH xKey IN hb_HKeys( h )
      cResult += ValType( xKey )
   NEXT

   RETURN cResult

STATIC FUNCTION THPos()

   LOCAL h := { "a" => 1, "b" => 2, "c" => 3 }, cResult

   cResult := hb_HKeyAt( h, 2 ) + "/" + hb_ntos( hb_HValueAt( h, 3 ) )
   hb_HValueAt( h, 1, 10 )
   cResult += "/" + hb_ntos( h[ "a" ] )
   cResult += "/" + V2S( hb_HPairAt( h, 2 ) )
   cResult += "/" + hb_ntos( hb_HPos( h, "c" ) )
   cResult += "/" + hb_ntos( hb_HPos( h, "x" ) )
   hb_HDelAt( h, 2 )

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THPosErr( bBlock )

   LOCAL h := { "a" => 1, "b" => 2, "c" => 3 }, cResult, oError

   BEGIN SEQUENCE WITH {| e | Break( e ) }
      Eval( bBlock, h )
      cResult := "no error"
   RECOVER USING oError
      cResult := ErrStr( oError )
   END SEQUENCE

   RETURN cResult

STATIC FUNCTION THBadKey( bBlock, xKey )

   LOCAL h := { => }, cResult, oError

   BEGIN SEQUENCE WITH {| e | Break( e ) }
      Eval( bBlock, h, xKey )
      cResult := "no error"
   RECOVER USING oError
      cResult := ErrStr( oError )
   END SEQUENCE

   RETURN cResult

STATIC FUNCTION THDel()

   LOCAL h := { "a" => 1, "b" => 2, "c" => 3, "d" => 4 }, cResult

   hb_HDel( h, "a" )
   hb_HDel( h, "x" )
   cResult := HDump( h )
   hb_HDel( h, "d" )
   cResult += "/" + HDump( h )
   hb_HDel( h, "b" )
   cResult += "/" + HDump( h )
   hb_HDel( h, "c" )
   cResult += "/" + HDump( h ) + "/" + hb_ntos( Len( h ) )
   h[ "x" ] := 1

   RETURN cResult + "/" + HDump( h )

/* delete every other key, check order and lookups, then add them again */
STATIC FUNCTION THDelMany( nCount )

   LOCAL h := { => }, n, cResult, lOK

   FOR n := 1 TO nCount
      h[ "k" + hb_ntos( n ) ] := n
   NEXT
   FOR n := 2 TO nCount STEP 2
      hb_HDel( h, "k" + hb_ntos( n ) )
   NEXT
   cResult := hb_ntos( Len( h ) )

   lOK := .T.
   FOR n := 1 TO Len( h )
      IF !( hb_HKeyAt( h, n ) == "k" + hb_ntos( n * 2 - 1 ) ) .OR. ;
         !( hb_HValueAt( h, n ) == n * 2 - 1 )
         lOK := .F.
      ENDIF
   NEXT
   cResult += "/" + iif( lOK, "OK", "order" )

   lOK := .T.
   FOR n := 1 TO nCount
      IF !( hb_HHasKey( h, "k" + hb_ntos( n ) ) == ( n % 2 == 1 ) ) .OR. ;
         ( n % 2 == 1 .AND. hb_HPos( h, "k" + hb_ntos( n ) ) != ( n + 1 ) / 2 )
         lOK := .F.
      ENDIF
   NEXT
   cResult += "/" + iif( lOK, "OK", "lookup" )

   FOR n := 2 TO nCount STEP 2
      h[ "k" + hb_ntos( n ) ] := n
   NEXT
   cResult += "/" + hb_ntos( Len( h ) )

   lOK := .T.
   FOR n := 1 TO Len( h )
      IF n <= nCount / 2
         lOK := lOK .AND. hb_HKeyAt( h, n ) == "k" + hb_ntos( n * 2 - 1 )
      ELSE
         lOK := lOK .AND. hb_HKeyAt( h, n ) == "k" + hb_ntos( Int( n - nCount / 2 ) * 2 )
      ENDIF
      lOK := lOK .AND. h[ hb_HKeyAt( h, n ) ] == Val( SubStr( hb_HKeyAt( h, n ), 2 ) )
   NEXT

   RETURN cResult + "/" + iif( lOK, "OK", "readd" )

STATIC FUNCTION THForEach()

   LOCAL h := { "a" => 1, "b" => 2, "c" => 3 }, v, cResult := ""

   FOR EACH v IN h
      cResult += iif( v:__enumIndex() == 1, "", "," ) + ;
                 v:__enumKey() + hb_ntos( v ) + ":" + hb_ntos( v:__enumIndex() )
   NEXT
   cResult += "/"
   FOR EACH v IN h DESCEND
      cResult += iif( v:__enumIndex() == 3, "", "," ) + v:__enumKey() + hb_ntos( v )
   NEXT
   FOR EACH v IN h
      v := v * 2
   NEXT

   RETURN cResult + "/" + V2S( hb_HValues( h ) )

/* deleting the current key inside FOR EACH shifts the following pairs */
STATIC FUNCTION THForEachDel()

   LOCAL h := { 1 => 1, 2 => 2, 3 => 3, 4 => 4, 5 => 5, 6 => 6 }, v, cResult := ""

   FOR EACH v IN h
      cResult += iif( v:__enumIndex() == 1, "", "," ) + hb_ntos( v:__enumKey() )
      IF v % 2 == 1
         hb_HDel( h, v:__enumKey() )
      ENDIF
   NEXT

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THForEachNested()

   LOCAL h := { 1 => 0, 2 => 1, 3 => 2 }, v1, v2, cResult := ""

   FOR EACH v1 IN h
      FOR EACH v2 IN h
         IF v2:__enumIndex() == v1:__enumIndex()
            v2 := v2 + v1:__enumKey()
         ENDIF
      NEXT
      cResult += iif( v1:__enumIndex() == 1, "", "," ) + ;
                 hb_ntos( v1:__enumKey() ) + ":" + hb_ntos( v1 + 1 )
   NEXT
   FOR EACH v1 IN h DESCEND
      v1 += 3
   NEXT

   RETURN cResult + "/" + V2S( hb_HValues( h ) )

/* keys added inside FOR EACH are visited, also when the hash grows */
STATIC FUNCTION THForEachAdd()

   LOCAL h := { 1 => 1, 2 => 2, 3 => 3 }, v, nVisited := 0, lOK := .T.

   FOR EACH v IN h
      ++nVisited
      IF Len( h ) < 100
         h[ Len( h ) + 1 ] := Len( h ) + 1
      ENDIF
      IF !( v == v:__enumKey() .AND. v == v:__enumIndex() )
         lOK := .F.
      ENDIF
   NEXT

   RETURN hb_ntos( nVisited ) + "/" + hb_ntos( Len( h ) ) + "/" + iif( lOK, "OK", "bad" )

STATIC FUNCTION THForEachDelAt()

   LOCAL h := { 1 => 1, 2 => 2, 3 => 3, 4 => 4, 5 => 5, 6 => 6 }, v, cResult := ""

   FOR EACH v IN h
      cResult += iif( v:__enumIndex() == 1, "", "," ) + hb_ntos( v:__enumKey() )
      IF v % 2 == 1
         hb_HDelAt( h, v:__enumIndex() )
      ENDIF
   NEXT

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THScan()

   LOCAL h := { "a" => 1, "b" => "x", "c" => 2.5, "d" => .T., "e" => NIL, "f" => 0d20200101 }
   LOCAL cResult

   cResult := hb_ntos( hb_HScan( h, "x" ) )
   cResult += "/" + hb_ntos( hb_HScan( h, 2.5 ) )
   cResult += "/" + hb_ntos( hb_HScan( h, .T. ) )
   cResult += "/" + hb_ntos( hb_HScan( h, NIL ) )
   cResult += "/" + hb_ntos( hb_HScan( h, 0d20200101 ) )
   cResult += "/" + hb_ntos( hb_HScan( h, {| k | k == "c" } ) )
   cResult += "/" + hb_ntos( hb_HScan( h, 1, 2 ) )
   cResult += "/" + hb_ntos( hb_HScan( h, "x", 1, 1 ) )
   cResult += "/" + hb_ntos( hb_HScan( { 1 => "abc" }, "ab" ) )
   cResult += "/" + hb_ntos( hb_HScan( { 1 => "abc" }, "ab",,, .T. ) )
   cResult += "/" + hb_ntos( hb_HScan( h, "zz" ) )

   RETURN cResult

/* hb_HHasKey() with the 3rd parameter returns the position of the greatest
   key smaller than the searched one when the key is not found (0 when there
   is no smaller key). With HB_HKEEPORDER it is the position of that key in
   the insertion order. */
STATIC FUNCTION THHasKeySoft( lKeepOrder )

   LOCAL h, nPos := -1, cResult

   IF lKeepOrder
      h := { 30 => 1, 10 => 2, 20 => 3 }
      cResult := V2S( hb_HHasKey( h, 25, @nPos ) ) + hb_ntos( nPos )
      cResult += "/" + V2S( hb_HHasKey( h, 15, @nPos ) ) + hb_ntos( nPos )
      cResult += "/" + V2S( hb_HHasKey( h, 5, @nPos ) ) + hb_ntos( nPos )
      cResult += "/" + V2S( hb_HHasKey( h, 35, @nPos ) ) + hb_ntos( nPos )
      cResult += "/" + V2S( hb_HHasKey( h, 20, @nPos ) ) + hb_ntos( nPos )
   ELSE
      h := { => }
      hb_HKeepOrder( h, .F. )
      h[ 30 ] := 1
      h[ 10 ] := 2
      h[ 20 ] := 3
      cResult := V2S( hb_HHasKey( h, 25, @nPos ) ) + hb_ntos( nPos )
      cResult += "/" + V2S( hb_HHasKey( h, 5, @nPos ) ) + hb_ntos( nPos )
      cResult += "/" + V2S( hb_HHasKey( h, 35, @nPos ) ) + hb_ntos( nPos )
      cResult += "/" + V2S( hb_HHasKey( h, 20, @nPos ) ) + hb_ntos( nPos )
   ENDIF

   RETURN cResult

STATIC FUNCTION THIn()

   LOCAL h := { "a" => 1, "b" => 2, 1 => 3 }

   RETURN V2S( "a" $ h ) + "/" + ;
          V2S( 1.0 $ h ) + "/" + ;
          V2S( "c" $ h ) + "/" + ;
          V2S( { "a" => 1 } $ h ) + "/" + ;
          V2S( { "a" => 2 } $ h )

STATIC FUNCTION THCase()

   LOCAL h := { "Abc" => 1 }, cResult

   cResult := V2S( hb_HCaseMatch( h ) )
   cResult += "/" + V2S( hb_HHasKey( h, "ABC" ) )
   cResult += "/" + V2S( hb_HCaseMatch( h, .F. ) )
   cResult += "/" + V2S( hb_HHasKey( h, "ABC" ) )
   h[ "aBC" ] := 2
   cResult += "/" + HDump( h )
   cResult += "/" + V2S( hb_HBinary( h ) )
   cResult += "/" + V2S( hb_HCaseMatch( h, .T. ) )
   h[ "ABC" ] := 3

   RETURN cResult + "/" + hb_ntos( Len( h ) )

STATIC FUNCTION THBinary()

   LOCAL h := { "b" => 1, "a" => 2, "B" => 3 }, cResult

   cResult := V2S( hb_HBinary( h ) )
   cResult += "/" + V2S( hb_HBinary( h, .F. ) )
   cResult += "/" + V2S( hb_HBinary( h ) )
   cResult += "/" + V2S( h[ "B" ] == 3 .AND. h[ "b" ] == 1 .AND. h[ "a" ] == 2 )

   RETURN cResult + "/" + V2S( hb_HHasKey( h, "A" ) )

/* keys which become equal after hb_HCaseMatch( h, .F. ) are kept */
STATIC FUNCTION THCaseDup()

   LOCAL h := { "Abc" => 1, "aBC" => 2, "ABC" => 3 }, cResult, cKey, cPos := ""

   hb_HCaseMatch( h, .F. )
   cResult := hb_ntos( Len( h ) ) + "/" + HDump( h )
   cResult += "/" + V2S( hb_HHasKey( h, "abc" ) )
   cResult += "/" + V2S( h[ "abc" ] >= 1 .AND. h[ "abc" ] <= 3 )
   hb_HCaseMatch( h, .T. )
   FOR EACH cKey IN { "Abc", "aBC", "ABC" }
      cPos += iif( cKey:__enumIndex() == 1, "", "," ) + hb_ntos( hb_HPos( h, cKey ) )
   NEXT

   RETURN cResult + "/" + cPos

STATIC FUNCTION THAutoAdd()

   LOCAL h := { => }, cResult, oError

   cResult := hb_ntos( hb_HAutoAdd( h ) )
   BEGIN SEQUENCE WITH {| e | Break( e ) }
      cResult += "/" + V2S( h[ "x" ] )
   RECOVER USING oError
      cResult += "/" + ErrStr( oError )
   END SEQUENCE
   hb_HAutoAdd( h, .T., 0 )
   cResult += "/" + V2S( h[ "y" ] ) + "/" + hb_ntos( Len( h ) )
   hb_HAutoAdd( h, HB_HAUTOADD_NEVER )
   cResult += "/" + hb_ntos( hb_HAutoAdd( h ) )
   BEGIN SEQUENCE WITH {| e | Break( e ) }
      h[ "new" ] := 1
      cResult += "/no error"
   RECOVER USING oError
      cResult += "/" + ErrStr( oError )
   END SEQUENCE

   RETURN cResult

STATIC FUNCTION THDefault()

   LOCAL h := { => }, h2 := { => }, cResult

   cResult := hb_HGetDef( h, "zz", "def" )
   cResult += "/" + hb_ntos( Len( h ) )
   cResult += "/" + hb_ntos( hb_HSetDef( h, "k", 5 ) )
   cResult += "/" + hb_ntos( hb_HSetDef( h, "k", 6 ) )

   hb_HAutoAdd( h2, .T., {} )
   AAdd( h2[ "a" ], 1 )
   cResult += "/" + hb_ntos( Len( h2[ "a" ] ) )

   RETURN cResult + "/" + V2S( h2[ "b" ] )

STATIC FUNCTION THGetRef()

   LOCAL h := { "a" => 1 }, x := 0, cResult

   cResult := V2S( hb_HGetRef( h, "a", @x ) ) + "/" + V2S( x )
   cResult += "/" + V2S( hb_HGetRef( h, "b", @x ) ) + "/" + V2S( x )

   RETURN cResult

STATIC PROCEDURE IncRef( x )
   x++
   RETURN

STATIC FUNCTION THByRef()

   LOCAL h := { "n" => 1 }, cResult, oError

   IncRef( @h[ "n" ] )
   cResult := hb_ntos( h[ "n" ] )
   BEGIN SEQUENCE WITH {| e | Break( e ) }
      IncRef( @h[ "new" ] )
      cResult += "/no error"
   RECOVER USING oError
      cResult += "/" + ErrStr( oError )
   END SEQUENCE

   RETURN cResult + "/" + hb_ntos( Len( h ) )

/* reference to a new key created by autoadd stays valid when the hash grows */
STATIC PROCEDURE GrowAndSet( h, x )

   LOCAL n

   FOR n := 1 TO 100
      h[ "g" + hb_ntos( n ) ] := n
   NEXT
   x := 5

   RETURN

STATIC FUNCTION THByRefAdd()

   LOCAL h := { "n" => 1 }, cResult, n

   hb_HAutoAdd( h, HB_HAUTOADD_ALWAYS )
   GrowAndSet( h, @h[ "new" ] )
   cResult := V2S( h[ "new" ] ) + "/" + hb_ntos( Len( h ) )
   FOR n := 1 TO 100
      hb_HDel( h, "g" + hb_ntos( n ) )
   NEXT

   RETURN cResult + "/" + HDump( h )

/* hash cannot be its own default value */
STATIC FUNCTION THSelfDefault()

   LOCAL h := { => }, cResult, oError

   hb_HAutoAdd( h, .T., h )
   cResult := hb_ntos( hb_HAutoAdd( h ) )
   BEGIN SEQUENCE WITH {| e | Break( e ) }
      cResult += "/" + V2S( h[ "x" ] )
   RECOVER USING oError
      cResult += "/" + ErrStr( oError )
   END SEQUENCE

   RETURN cResult + "/" + hb_ntos( Len( h ) )

STATIC FUNCTION THKeysValues()

   LOCAL h := { "c" => 1, "a" => 2, 1 => 3 }

   RETURN V2S( hb_HKeys( h ) ) + "/" + V2S( hb_HValues( h ) ) + "/" + ;
          V2S( h:Keys ) + "/" + V2S( h:Values )

STATIC FUNCTION THFillClear()

   LOCAL h := { "a" => 1, "b" => 2 }, cResult

   cResult := HDump( hb_HFill( h, 0 ) )
   hb_HClear( h )
   cResult += "/" + hb_ntos( Len( h ) )
   h[ "c" ] := 1

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THClone()

   LOCAL h := { "a" => { 1 } }, c, cResult

   h[ "self" ] := h
   c := hb_HClone( h )
   AAdd( c[ "a" ], 2 )
   cResult := hb_ntos( Len( h[ "a" ] ) ) + "/" + hb_ntos( Len( c[ "a" ] ) )
   cResult += "/" + V2S( c[ "self" ] == c )
   cResult += "/" + V2S( c[ "self" ] == h )
   cResult += "/" + V2S( h[ "self" ] == h )

   RETURN cResult

STATIC FUNCTION THCopy()

   LOCAL hSrc := { "a" => 1, "b" => 2, "c" => 3 }, hDst := { "x" => 0 }, cResult

   cResult := HDump( hb_HCopy( hSrc, hDst ) )
   hDst := { => }
   hb_HCopy( hSrc, hDst, 2, 2 )

   RETURN cResult + "/" + HDump( hDst )

STATIC FUNCTION THMerge( xAction )

   LOCAL hDst := { "a" => 1, "b" => 2 }

   RETURN HDump( hb_HMerge( hDst, { "b" => 3, "c" => 4 }, xAction ) )

STATIC FUNCTION THEval()

   LOCAL h := { "a" => 1, "b" => 2, "c" => 3 }, nSum := 0, nSum2 := 0, cResult := ""

   hb_HEval( h, {| k, v | HB_SYMBOL_UNUSED( k ), nSum += v } )
   hb_HEval( h, {| k, v | HB_SYMBOL_UNUSED( k ), nSum2 += v }, 2, 2 )
   hb_HEval( h, {| k, v, n | cResult += k + hb_ntos( v ) + iif( n > 0, "", "?" ) } )

   RETURN hb_ntos( nSum ) + "/" + hb_ntos( nSum2 ) + "/" + cResult

STATIC FUNCTION THAllocate()

   LOCAL h := { "a" => 1, "b" => 2 }, cResult

   hb_HAllocate( h, 1000 )
   cResult := HDump( h )
   h[ "c" ] := 3
   hb_HAllocate( h, 0 )

   RETURN cResult + "/" + HDump( h )

STATIC FUNCTION THSerial()

   LOCAL h, h2, n, cResult

   h := { "b" => 1, 2 => "x", 0d20200101 => { 1, 2 }, "a" => { "n" => 1 } }
   h2 := hb_Deserialize( hb_Serialize( h ) )
   cResult := iif( HDump( h2 ) == HDump( h ) .AND. ;
                   hb_HKeepOrder( h2 ) .AND. hb_HBinary( h2 ), "OK", "plain" )

   h := { "Abc" => 1 }
   hb_HCaseMatch( h, .F. )
   h2 := hb_Deserialize( hb_Serialize( h ) )
   cResult += "/" + iif( hb_HHasKey( h2, "ABC" ) .AND. ! hb_HCaseMatch( h2 ), "OK", "case" )

   h := { => }
   hb_HKeepOrder( h, .F. )
   h[ "b" ] := 1
   h[ "a" ] := 2
   h2 := hb_Deserialize( hb_Serialize( h ) )
   h2[ "0" ] := 3
   cResult += "/" + iif( HDump( h2 ) == '"0"=3,"a"=2,"b"=1', "OK", "sorted" )

   h := { => }
   hb_HAutoAdd( h, .T., "def" )
   h2 := hb_Deserialize( hb_Serialize( h ) )
   cResult += "/" + iif( h2[ "zz" ] == "def" .AND. Len( h2 ) == 1, "OK", "autoadd" )

   h := { => }
   FOR n := 1000 TO 1 STEP -1
      h[ "k" + hb_ntos( Int( n * 7919 % 1009 ) ) ] := n
   NEXT
   h2 := hb_Deserialize( hb_Serialize( h ) )
   cResult += "/" + iif( HDump( h2 ) == HDump( h ) .AND. ;
                         h2[ "k" + hb_ntos( Int( 500 * 7919 % 1009 ) ) ] == 500, "OK", "big" )

   RETURN cResult

/* duplicated key (the last value is used) or key with wrong type
   (it's removed) in corrupted serialized data */
STATIC FUNCTION THBadSerial( lKeepOrder, lWrongType )

   LOCAL h := { => }, n, c, cResult

   hb_HKeepOrder( h, lKeepOrder )
   FOR n := 1 TO 5
      h[ "kk" + hb_ntos( n ) ] := n
   NEXT
   c := StrTran( hb_Serialize( h ), hb_Serialize( "kk2" ), ;
                 iif( lWrongType, hb_Serialize( .T. ), hb_Serialize( "kk1" ) ) )
   h := hb_Deserialize( c )
   cResult := hb_ntos( Len( h ) ) + "/" + HDump( h ) + "/" + V2S( hb_HKeys( h ) )
   /* the hash has to work after it */
   hb_HDelAt( h, 2 )
   h[ "kk3" ] := 0
   IF Len( h ) != 4 .OR. ! h[ "kk3" ] == 0 .OR. hb_HPos( h, "kk3" ) != iif( lKeepOrder, 4, 2 )
      cResult += "/broken"
   ENDIF

   RETURN cResult

STATIC FUNCTION THJson()
   RETURN hb_jsonEncode( { "b" => 1, "a" => { "y" => 2, "x" => 3 } } ) + "/" + ;
          HDump( hb_jsonDecode( '{"z":1,"y":2,"z":3}' ) )

STATIC FUNCTION THGC()

   LOCAL h := { => }, a, n

   FOR n := 1 TO 1000
      a := { h, n }
      h[ n ] := a
      h[ "s" + hb_ntos( n ) ] := { "x" => a }
   NEXT
   FOR n := 1 TO 1000 STEP 3
      hb_HDel( h, n )
   NEXT
   a := NIL
   hb_gcAll( .T. )
   FOR n := 1 TO 1000
      IF hb_HHasKey( h, n ) != ( ( n - 1 ) % 3 != 0 ) .OR. ;
         !( h[ "s" + hb_ntos( n ) ][ "x" ][ 2 ] == n ) .OR. ;
         !( h[ "s" + hb_ntos( n ) ][ "x" ][ 1 ] == h )
         RETURN "bad " + hb_ntos( n )
      ENDIF
   NEXT

   RETURN "OK"

/* random operations on a hash compared with a model which keeps
   keys and values in two arrays in the expected iteration order:
      1 - default hash (binary, keeps insertion order), numeric (integer and
          double), date and string keys
      2 - sorted hash (hb_HKeepOrder( h, .F. ))
      3 - case insensitive hash keeping insertion order
 */
STATIC FUNCTION THRandom( nMode, nOps )

   LOCAL h := { => }, aKeys := {}, aVals := {}
   LOCAL nSeed := 12345 * nMode, nOp, xKey, nPos, nCheck, xVal, v

   IF nMode == 2
      hb_HKeepOrder( h, .F. )
   ELSEIF nMode == 3
      hb_HCaseMatch( h, .F. )
   ENDIF

   FOR nOp := 1 TO nOps
      nSeed := RndNext( nSeed )
      xKey := RndKey( nMode, nSeed )
      nPos := ModelFind( nMode, aKeys, xKey )
      nSeed := RndNext( nSeed )
      SWITCH Int( Int( nSeed / 65536 ) % 10 )
      CASE 0
      CASE 1
      CASE 2
      CASE 3
         /* assign */
         xVal := iif( nOp % 7 == 0, { nOp }, nOp )
         h[ xKey ] := xVal
         IF nPos == 0
            IF nMode == 2
               nPos := ModelSortPos( aKeys, xKey )
               hb_AIns( aKeys, nPos, xKey, .T. )
               hb_AIns( aVals, nPos, xVal, .T. )
            ELSE
               AAdd( aKeys, xKey )
               AAdd( aVals, xVal )
            ENDIF
         ELSE
            aVals[ nPos ] := xVal
         ENDIF
         EXIT
      CASE 4
      CASE 5
         /* delete by key */
         hb_HDel( h, xKey )
         IF nPos != 0
            hb_ADel( aKeys, nPos, .T. )
            hb_ADel( aVals, nPos, .T. )
         ENDIF
         EXIT
      CASE 6
         /* delete by position */
         IF Len( aKeys ) > 0
            nPos := Int( Int( nSeed / 16 ) % Len( aKeys ) ) + 1
            hb_HDelAt( h, nPos )
            hb_ADel( aKeys, nPos, .T. )
            hb_ADel( aVals, nPos, .T. )
         ENDIF
         EXIT
      CASE 7
         /* lookup */
         IF hb_HHasKey( h, xKey ) != ( nPos != 0 ) .OR. hb_HPos( h, xKey ) != nPos
            RETURN "find " + hb_ntos( nOp )
         ENDIF
         IF nPos != 0 .AND. ! ValEq( hb_HGetDef( h, xKey ), aVals[ nPos ] )
            RETURN "value " + hb_ntos( nOp )
         ENDIF
         EXIT
      CASE 8
         /* positional access */
         IF Len( aKeys ) > 0
            nPos := Int( Int( nSeed / 16 ) % Len( aKeys ) ) + 1
            IF ! KeyEq( hb_HKeyAt( h, nPos ), aKeys[ nPos ] ) .OR. ;
               ! ValEq( hb_HValueAt( h, nPos ), aVals[ nPos ] )
               RETURN "pos " + hb_ntos( nOp )
            ENDIF
         ENDIF
         EXIT
      OTHERWISE
         /* sometimes clear everything */
         IF Int( nSeed / 16 ) % 97 == 0
            hb_HClear( h )
            aKeys := {}
            aVals := {}
         ENDIF
      ENDSWITCH

      IF nOp % 500 == 0
         hb_gcAll()
      ENDIF

      IF nOp % 100 == 0 .OR. nOp == nOps
         IF Len( h ) != Len( aKeys )
            RETURN "len " + hb_ntos( nOp )
         ENDIF
         FOR nCheck := 1 TO Len( aKeys )
            IF ! KeyEq( hb_HKeyAt( h, nCheck ), aKeys[ nCheck ] ) .OR. ;
               ! ValEq( hb_HValueAt( h, nCheck ), aVals[ nCheck ] )
               RETURN "order " + hb_ntos( nOp )
            ENDIF
         NEXT
         FOR EACH v IN h
            IF ! KeyEq( v:__enumKey(), aKeys[ v:__enumIndex() ] ) .OR. ;
               ! ValEq( v, aVals[ v:__enumIndex() ] )
               RETURN "foreach " + hb_ntos( nOp )
            ENDIF
         NEXT
         FOR nCheck := 1 TO Len( aKeys )
            IF hb_HPos( h, aKeys[ nCheck ] ) != nCheck
               RETURN "hpos " + hb_ntos( nOp )
            ENDIF
         NEXT
      ENDIF
   NEXT

   RETURN "OK"

/* LCG which is exact also in builds without 64-bit integers */
STATIC FUNCTION RndNext( nSeed )
   RETURN Int( ( nSeed * 69069 + 1 ) % 4294967296 )

STATIC FUNCTION RndKey( nMode, nSeed )

   LOCAL n := Int( Int( nSeed / 256 ) % 300 ), cKey, i

   SWITCH nMode
   CASE 1
      IF n % 3 == 0
         RETURN "k" + StrZero( n, 4 )
      ELSEIF n % 5 == 1
         RETURN 0d20200101 + n
      ELSEIF Int( nSeed / 8 ) % 2 == 1
         RETURN n * 1.0                 /* the same key as integer n */
      ENDIF
      RETURN n
   CASE 2
      IF n % 2 == 0
         RETURN n - 150
      ENDIF
      RETURN "k" + StrZero( n, 4 )
   ENDSWITCH

   /* mixed case keys */
   cKey := "k" + StrZero( n, 4 )
   FOR i := 1 TO Len( cKey )
      IF Int( nSeed / ( 2 ^ ( i + 2 ) ) ) % 2 == 1
         cKey := Stuff( cKey, i, 1, Upper( SubStr( cKey, i, 1 ) ) )
      ENDIF
   NEXT

   RETURN cKey

STATIC FUNCTION KeyEq( xKey1, xKey2 )
   RETURN ValType( xKey1 ) == ValType( xKey2 ) .AND. ;
          iif( HB_ISNUMERIC( xKey1 ), ;
               xKey1 == xKey2 .AND. hb_ntos( xKey1 ) == hb_ntos( xKey2 ), ;
               xKey1 == xKey2 )

STATIC FUNCTION ValEq( xVal1, xVal2 )

   IF HB_ISARRAY( xVal1 ) .AND. HB_ISARRAY( xVal2 )
      RETURN Len( xVal1 ) == 1 .AND. Len( xVal2 ) == 1 .AND. xVal1[ 1 ] == xVal2[ 1 ]
   ENDIF

   RETURN ValType( xVal1 ) == ValType( xVal2 ) .AND. xVal1 == xVal2

STATIC FUNCTION ModelFind( nMode, aKeys, xKey )

   IF nMode == 3
      RETURN AScan( aKeys, {| x | Upper( x ) == Upper( xKey ) } )
   ENDIF

   RETURN AScan( aKeys, {| x | ValType( x ) == ValType( xKey ) .AND. x == xKey } )

/* numbers before strings, the strings in tests have the same length */
STATIC FUNCTION ModelSortPos( aKeys, xKey )

   LOCAL nPos := 1

   DO WHILE nPos <= Len( aKeys ) .AND. ModelLess( aKeys[ nPos ], xKey )
      ++nPos
   ENDDO

   RETURN nPos

STATIC FUNCTION ModelLess( x1, x2 )

   IF ValType( x1 ) == ValType( x2 )
      RETURN x1 < x2
   ENDIF

   RETURN HB_ISNUMERIC( x1 )

/* --- nested structures --- */

STATIC FUNCTION THNested()

   LOCAL h, g, n := 0, c

   h := { "cliente" => { "nome" => "JOAO", "end" => { "rua" => "A", "num" => 123 } }, ;
          "itens" => { { "cod" => 1, "qtd" => 2 }, { "cod" => 7, "qtd" => 5, "tags" => { "x", "y" } } }, ;
          "matriz" => { { 1, 2 }, { 3, 4 } } }
   c := h[ "cliente" ][ "nome" ] + "/" + h[ "cliente" ][ "end" ][ "rua" ] + "/" + ;
        hb_ntos( h[ "cliente" ][ "end" ][ "num" ] ) + "/" + hb_ntos( Len( h[ "itens" ] ) ) + "/" + ;
        hb_ntos( h[ "itens" ][ 2 ][ "qtd" ] ) + "/" + h[ "itens" ][ 2 ][ "tags" ][ 2 ] + "/" + ;
        hb_ntos( h[ "matriz" ][ 2 ][ 1 ] )
   h[ "cliente" ][ "end" ][ "num" ] += 10
   h[ "itens" ][ 1 ][ "qtd" ]++
   ++h[ "itens" ][ 2 ][ "qtd" ]
   h[ "matriz" ][ 1 ][ 2 ] *= 100
   h[ "cliente" ][ "end" ][ "cep" ] := { "zona" => "S", "digitos" => { 0, 6, 0 } }
   h[ "cliente" ][ "end" ][ "cep" ][ "digitos" ][ 3 ] := 9
   AAdd( h[ "itens" ], { "cod" => 9, "qtd" => 1, "sub" => { "a" => { "b" => { "c" => "deep" } } } } )
   c += "/" + hb_ntos( h[ "cliente" ][ "end" ][ "num" ] ) + "/" + hb_ntos( h[ "itens" ][ 1 ][ "qtd" ] ) + ;
        "/" + hb_ntos( h[ "itens" ][ 2 ][ "qtd" ] ) + "/" + hb_ntos( h[ "matriz" ][ 1 ][ 2 ] ) + ;
        "/" + h[ "cliente" ][ "end" ][ "cep" ][ "zona" ] + ;
        "/" + hb_ntos( h[ "cliente" ][ "end" ][ "cep" ][ "digitos" ][ 3 ] ) + ;
        "/" + hb_ntos( Len( h[ "itens" ] ) ) + "/" + h[ "itens" ][ 3 ][ "sub" ][ "a" ][ "b" ][ "c" ]
   FOR EACH g IN h[ "itens" ]
      n += g[ "qtd" ] * g[ "cod" ]
   NEXT

   RETURN c + "/total " + hb_ntos( n )

STATIC FUNCTION THNestedArray()

   LOCAL a := { { => }, { "k" => {} } }

   a[ 1 ][ "novo" ] := { 1, { "dois" => 2 } }
   AAdd( a[ 2 ][ "k" ], { "z" => 26 } )
   a[ 2 ][ "k" ][ 1 ][ "w" ] := { "x" }

   RETURN hb_ntos( a[ 1 ][ "novo" ][ 2 ][ "dois" ] ) + "/" + hb_ntos( a[ 2 ][ "k" ][ 1 ][ "z" ] ) + "/" + ;
          hb_ntos( Len( a[ 2 ][ "k" ] ) ) + "/" + a[ 2 ][ "k" ][ 1 ][ "w" ][ 1 ]

/* hashes are shared by reference, hb_HClone() copies all levels */
STATIC FUNCTION THShared()

   LOCAL h := { "cliente" => { "nome" => "JOAO", "end" => { "rua" => "A", "cep" => { 0, 6 } } } }
   LOCAL g, c

   g := h[ "cliente" ]
   g[ "nome" ] := "MARIA"
   c := h[ "cliente" ][ "nome" ]
   g := hb_HClone( h[ "cliente" ] )
   g[ "nome" ] := "ANA"
   g[ "end" ][ "rua" ] := "B"
   g[ "end" ][ "cep" ][ 1 ] := 5

   RETURN c + "/" + h[ "cliente" ][ "nome" ] + "/" + h[ "cliente" ][ "end" ][ "rua" ] + "/" + ;
          hb_ntos( h[ "cliente" ][ "end" ][ "cep" ][ 1 ] ) + "/" + ;
          g[ "nome" ] + "/" + g[ "end" ][ "rua" ] + "/" + hb_ntos( g[ "end" ][ "cep" ][ 1 ] )

/* shared and cyclic parts stay shared and cyclic in the copy */
STATIC FUNCTION THCloneCycles()

   LOCAL g := { "self" => NIL, "lista" => { NIL, NIL }, "a" => { 1 } }, e

   g[ "self" ] := g
   g[ "lista" ][ 1 ] := g
   g[ "lista" ][ 2 ] := g[ "lista" ]
   g[ "b" ] := g[ "a" ]
   e := hb_HClone( g )

   RETURN V2S( e == g ) + "/" + V2S( e[ "self" ] == e ) + "/" + V2S( e[ "lista" ][ 1 ] == e ) + "/" + ;
          V2S( e[ "lista" ][ 2 ] == e[ "lista" ] ) + "/" + V2S( e[ "lista" ] == g[ "lista" ] ) + "/" + ;
          V2S( e[ "a" ] == e[ "b" ] ) + "/" + V2S( e[ "a" ] == g[ "a" ] )

/* AClone() copies hashes inside arrays */
STATIC FUNCTION THAClone()

   LOCAL g := { "self" => NIL, "lista" => { 1 } }, a

   g[ "self" ] := g
   a := AClone( { g, g, { g[ "lista" ] } } )

   RETURN V2S( a[ 1 ] == a[ 2 ] ) + "/" + V2S( a[ 1 ] == g ) + "/" + ;
          V2S( a[ 1 ][ "self" ] == a[ 1 ] ) + "/" + V2S( a[ 3 ][ 1 ] == a[ 1 ][ "lista" ] )

/* deep chain of hashes and arrays: copies, serialization, JSON, release */
STATIC FUNCTION THDeep( nDepth )

   LOCAL h := { => }, g, c

   DeepFill( h, nDepth )
   g := hb_HClone( h )
   c := "clone " + hb_ntos( DeepWalk( g ) )
   DeepBottom( g )[ "fim" ] := "copia"
   c += "/" + DeepBottom( g )[ "fim" ] + "/" + DeepBottom( h )[ "fim" ]
   c += "/serial " + hb_ntos( DeepWalk( hb_Deserialize( hb_Serialize( h ) ) ) )
   c += "/json " + hb_ntos( DeepWalk( hb_jsonDecode( hb_jsonEncode( h ) ) ) )
   DeepFree( nDepth )
   hb_gcAll( .T. )

   RETURN c + "/free"

/* the chain is released when the function returns */
STATIC PROCEDURE DeepFree( nDepth )

   LOCAL h := { => }

   DeepFill( h, nDepth )
   DeepFill( h[ "n" ][ 1 ], nDepth )

   RETURN

STATIC PROCEDURE DeepFill( node, nDepth )

   LOCAL i

   FOR i := 1 TO nDepth
      node[ "n" ] := iif( i % 2 == 0, { => }, { NIL } )
      node := node[ "n" ]
      IF HB_ISARRAY( node )
         node[ 1 ] := { => }
         node := node[ 1 ]
      ENDIF
   NEXT
   node[ "fim" ] := "fundo"

   RETURN

STATIC FUNCTION DeepBottom( node )

   DO WHILE !( "fim" $ node )
      node := node[ "n" ]
      IF HB_ISARRAY( node )
         node := node[ 1 ]
      ENDIF
   ENDDO

   RETURN node

STATIC FUNCTION DeepWalk( node )

   LOCAL n := 0

   DO WHILE HB_ISHASH( node ) .AND. !( "fim" $ node )
      node := node[ "n" ]
      IF HB_ISARRAY( node )
         node := node[ 1 ]
      ENDIF
      n++
   ENDDO

   RETURN iif( HB_ISHASH( node ) .AND. node[ "fim" ] == "fundo", n, -n )

/* many hashes in an array, the last one refers to the array */
STATIC FUNCTION THWide( nCount )

   LOCAL a := Array( nCount ), g, v, i, s := 0

   FOR i := 1 TO nCount
      a[ i ] := { "i" => i, "v" => { i, { "q" => i * i } } }
   NEXT
   a[ nCount ][ "eu" ] := a
   g := AClone( a )
   FOR EACH v IN g
      s += v[ "v" ][ 2 ][ "q" ]
      v[ "v" ][ 2 ][ "q" ] := 0
   NEXT

   RETURN hb_ntos( s ) + "/" + hb_ntos( a[ 2 ][ "v" ][ 2 ][ "q" ] ) + "/" + ;
          V2S( g[ nCount ][ "eu" ] == g ) + "/" + V2S( g[ nCount ][ "eu" ] == a )

/* GC working while hashes keep values of all types */
STATIC FUNCTION THGCMixed( nCount )

   LOCAL h := { => }, i, v, nLen := 0, cResult := "OK"

   FOR i := 1 TO nCount
      h[ "k" + hb_ntos( i ) ] := { "s" => Replicate( Chr( 65 + i % 26 ), i % 50 ), ;
         "a" => { i, Str( i ) }, "b" => {| x | x + i }, "d" => 0d20240101 + i % 365, ;
         "h" => { i => { "x" => i } } }
      IF i % 3 == 0
         hb_HDel( h, "k" + hb_ntos( i - 1 ) )
      ENDIF
      IF i % 5000 == 0
         hb_gcAll( .T. )
      ENDIF
   NEXT
   hb_gcAll( .T. )
   FOR EACH v IN h
      nLen++
      i := v[ "a" ][ 1 ]
      IF !( v:__enumKey() == "k" + hb_ntos( i ) ) .OR. Val( v[ "a" ][ 2 ] ) != i .OR. ;
         Eval( v[ "b" ], 1 ) != i + 1 .OR. Len( v[ "s" ] ) != i % 50 .OR. ;
         v[ "d" ] != 0d20240101 + i % 365 .OR. v[ "h" ][ i ][ "x" ] != i
         cResult := "bad " + v:__enumKey()
         EXIT
      ENDIF
   NEXT

   RETURN hb_ntos( nLen ) + "/" + cResult

/* compound assignments to hash items */
STATIC FUNCTION THCompound()

   LOCAL h := { "n" => 1 }, cResult, oError

   BEGIN SEQUENCE WITH {| e | Break( e ) }
      h[ "new" ] += 1
      cResult := "no error"
   RECOVER USING oError
      cResult := ErrStr( oError )
   END SEQUENCE
   cResult += "/" + hb_ntos( Len( h ) )
   h[ "n" ]++
   cResult += "/" + hb_ntos( h[ "n" ] )
   h[ "n" ] += 1
   cResult += "/" + hb_ntos( h[ "n" ] )
   h[ "n" ] *= 4
   cResult += "/" + hb_ntos( h[ "n" ] )
   hb_HAutoAdd( h, HB_HAUTOADD_ASSIGN )
   BEGIN SEQUENCE WITH {| e | Break( e ) }
      h[ "x" ]++
      cResult += "/no error"
   RECOVER USING oError
      cResult += "/" + ErrStr( oError )
   END SEQUENCE

   RETURN cResult

/* hash literal with wrong key */
STATIC FUNCTION THBadLiteral()

   LOCAL xKey := .T., cResult, oError

   BEGIN SEQUENCE WITH {| e | Break( e ) }
      cResult := V2S( { "z" => 0, xKey => 1 } )
   RECOVER USING oError
      cResult := ErrStr( oError ) + "/" + hb_ntos( Len( oError:args ) )
   END SEQUENCE

   RETURN cResult

/* static variable initialized by hash literal */
STATIC FUNCTION THStatic()
   RETURN hb_ntos( HCounter( "a" ) ) + "/" + hb_ntos( HCounter( "a" ) ) + "/" + ;
          hb_ntos( HCounter( "b" ) ) + "/" + hb_ntos( HCounter( "b" ) )

STATIC FUNCTION HCounter( cKey )

   STATIC s_hCounts := { "a" => 0, "b" => { 0 } }

   IF HB_ISARRAY( s_hCounts[ cKey ] )
      RETURN ++s_hCounts[ cKey ][ 1 ]
   ENDIF

   RETURN ++s_hCounts[ cKey ]

/* --- sizes --- */

/* sizes from 1 to 20 (small hashes are scanned, bigger ones use index),
   keys of all types, holes after deleting, positions and copies */
STATIC FUNCTION THSizes( lKeepOrder )

   LOCAL n, cBad := ""

   FOR n := 1 TO 20
      cBad += SizeCheck( n, lKeepOrder )
   NEXT

   RETURN cBad

STATIC FUNCTION SizeCheck( n, lKeepOrder )

   LOCAL h := { => }, i, c := "", aOrder := {}, o, xKey

   hb_HKeepOrder( h, lKeepOrder )
   FOR i := 1 TO n
      h[ i ] := i * 10
      h[ i + 0.5 ] := -i
      h[ "k" + hb_ntos( i ) ] := i
      h[ 0d20240101 + i ] := i
   NEXT
   IF Len( h ) != 4 * n
      c += "len" + hb_ntos( n ) + " "
   ENDIF
   FOR i := 1 TO n
      IF !( i $ h ) .OR. h[ i ] != i * 10 .OR. !( ( i + 0.5 ) $ h ) .OR. ;
         h[ "k" + hb_ntos( i ) ] != i .OR. h[ 0d20240101 + i ] != i .OR. h[ i * 1.0 ] != i * 10
         c += "find" + hb_ntos( n ) + " "
      ENDIF
      h[ i ] += 1
      h[ "k" + hb_ntos( i ) ]++
   NEXT
   FOR i := 1 TO n STEP 2
      hb_HDel( h, i )
      hb_HDel( h, "k" + hb_ntos( i ) )
   NEXT
   FOR i := 1 TO n
      IF ( i $ h ) != ( i % 2 == 0 ) .OR. ( ( "k" + hb_ntos( i ) ) $ h ) != ( i % 2 == 0 )
         c += "del" + hb_ntos( n ) + " "
      ELSEIF i % 2 == 0 .AND. ( h[ i ] != i * 10 + 1 .OR. h[ "k" + hb_ntos( i ) ] != i + 1 )
         c += "value" + hb_ntos( n ) + " "
      ENDIF
   NEXT
   /* holes are never equal to any key */
   IF 0 $ h .OR. 0.0 $ h .OR. "" $ h
      c += "hole" + hb_ntos( n ) + " "
   ENDIF
   /* expected order */
   IF lKeepOrder
      FOR i := 1 TO n
         IF i % 2 == 0
            AAdd( aOrder, i )
         ENDIF
         AAdd( aOrder, i + 0.5 )
         IF i % 2 == 0
            AAdd( aOrder, "k" + hb_ntos( i ) )
         ENDIF
         AAdd( aOrder, 0d20240101 + i )
      NEXT
   ELSE
      /* numbers, dates and strings (shorter first in binary hashes) */
      FOR i := 1 TO n
         IF i % 2 == 0
            AAdd( aOrder, i )
         ENDIF
         AAdd( aOrder, i + 0.5 )
      NEXT
      FOR i := 1 TO n
         AAdd( aOrder, 0d20240101 + i )
      NEXT
      o := {}
      FOR i := 2 TO n STEP 2
         AAdd( o, "k" + hb_ntos( i ) )
      NEXT
      FOR EACH xKey IN ASort( o,,, {| x, y | iif( Len( x ) == Len( y ), x < y, Len( x ) < Len( y ) ) } )
         AAdd( aOrder, xKey )
      NEXT
   ENDIF
   IF Len( aOrder ) != Len( h )
      c += "order" + hb_ntos( n ) + " "
   ELSE
      FOR i := 1 TO Len( aOrder )
         IF ! KeyEq( hb_HKeyAt( h, i ), aOrder[ i ] ) .OR. hb_HPos( h, aOrder[ i ] ) != i
            c += "pos" + hb_ntos( n ) + " "
            EXIT
         ENDIF
      NEXT
   ENDIF
   o := hb_HClone( h )
   FOR i := 1 TO Len( aOrder )
      IF !( aOrder[ i ] $ o ) .OR. !( o[ aOrder[ i ] ] == h[ aOrder[ i ] ] ) .OR. ;
         ! KeyEq( hb_HKeyAt( o, i ), aOrder[ i ] )
         c += "copy" + hb_ntos( n ) + " "
         EXIT
      ENDIF
   NEXT
   FOR i := 1 TO n STEP 2
      h[ i ] := -1
   NEXT
   IF Len( h ) != 3 * n + Int( n / 2 ) .OR. ;
      ( lKeepOrder .AND. hb_HKeyAt( h, Len( h ) ) != n - 1 + n % 2 )
      c += "readd" + hb_ntos( n ) + " "
   ENDIF

   RETURN c

/* big hashes: index slot width changes at 255 and 65535 pairs,
   integer keys with the same low bits */
STATIC FUNCTION THBigSizes()

   LOCAL h := { => }, i, n, lOK := .T., cResult

   FOR i := 1 TO 70000
      h[ i * 1048576 ] := i
      IF ( i >= 250 .AND. i <= 260 ) .OR. ( i >= 65530 .AND. i <= 65540 )
         FOR n := 1 TO i STEP Max( 1, Int( i / 97 ) )
            IF h[ n * 1048576 ] != n .OR. hb_HPos( h, n * 1048576 ) != n
               lOK := .F.
            ENDIF
         NEXT
      ENDIF
   NEXT
   cResult := iif( lOK, "OK", "grow" )
   lOK := .T.
   FOR i := 1 TO 70000
      IF h[ i * 1048576 ] != i
         lOK := .F.
      ENDIF
   NEXT
   cResult += "/" + iif( lOK, "OK", "find" )
   FOR i := 1 TO 70000 STEP 2
      hb_HDel( h, i * 1048576 )
   NEXT
   cResult += "/" + hb_ntos( Len( h ) )
   lOK := .T.
   FOR i := 1 TO Len( h ) STEP 7
      IF hb_HKeyAt( h, i ) != i * 2 * 1048576 .OR. hb_HPos( h, i * 2 * 1048576 ) != i
         lOK := .F.
      ENDIF
   NEXT

   RETURN cResult + "/" + iif( lOK, "OK", "pos" )

/* deleting the first pair many times */
STATIC FUNCTION THFrontDelete( nCount )

   LOCAL h := { => }, i

   FOR i := 1 TO nCount
      h[ "k" + hb_ntos( i ) ] := i
   NEXT
   FOR i := 1 TO nCount - 1
      hb_HDelAt( h, 1 )
      IF Len( h ) != nCount - i .OR. hb_HValueAt( h, 1 ) != i + 1 .OR. ;
         hb_HValueAt( h, Len( h ) ) != nCount .OR. hb_HPos( h, "k" + hb_ntos( nCount ) ) != Len( h )
         RETURN "bad " + hb_ntos( i )
      ENDIF
   NEXT

   RETURN "OK"

/* --- codeblocks which change the hash --- */

/* hb_HMerge() merges the pair given to codeblock even if the codeblock
   changes or deletes it */
STATIC FUNCTION THMergeBlock()

   LOCAL h, g, cResult

   h := { "a" => 1, "b" => 2, "c" => 3 }
   g := { => }
   hb_HMerge( g, h, {| k, v | h[ k ] := v * 100, .T. } )
   cResult := HDump( g )

   h := { "a" => 1, "b" => 2, "c" => 3 }
   g := { => }
   hb_HMerge( g, h, {| k | iif( k == "a" .OR. k == "c", hb_HDel( h, k ), NIL ), .T. } )
   cResult += "/" + HDump( g )

   h := { "a" => 1, "b" => 2, "c" => 3 }
   g := { => }
   hb_HMerge( g, h, {| k | iif( k == "a", hb_HClear( h ), NIL ), .T. } )
   cResult += "/" + HDump( g )

   h := { "a" => 1 }
   g := { => }
   hb_HMerge( g, h, {|| AEval( Array( 100 ), {| x, i | HB_SYMBOL_UNUSED( x ), h[ i ] := i } ), .T. } )

   RETURN cResult + "/" + HDump( g ) + ":" + hb_ntos( Len( h ) )

STATIC FUNCTION THEvalChange()

   LOCAL h, c := ""

   h := { 1 => "a", 2 => "b", 3 => "c", 4 => "d" }
   hb_HEval( h, {| k, v | c += v, iif( k == 1, hb_HDel( h, 3 ), NIL ) } )
   c += "/" + hb_ntos( Len( h ) )
   h := { 1 => 1, 2 => 2, 3 => 3 }
   c += "/" + hb_ntos( hb_HScan( h, {|| hb_HClear( h ), .F. } ) ) + "/" + hb_ntos( Len( h ) )

   RETURN c

/* --- keys of all types --- */

STATIC FUNCTION THKeyMatrix( nHash )

   LOCAL aKeys := { "a", "A", "", " a", "a ", "B", 1, 1.0, -0.0, 0, 2.5, 0.1 + 0.2, ;
                    1000000000000, 0d20240229, hb_SToD( "" ), .T., NIL, {} }
   LOCAL h, xKey, c := ""

   IF nHash == 3
      h := { => }
   ELSE
      h := { "a" => 1, "B" => 2, "" => 3, 1 => 4, 2.5 => 5, 0d20240229 => 6, 0 => 7 }
      hb_HCaseMatch( h, nHash == 1 )
   ENDIF

   FOR EACH xKey IN aKeys
      c += iif( xKey:__enumIndex() == 1, "", " " ) + ;
           KeyProbe( {|| h[ xKey ] } ) + "," + ;
           KeyProbe( {|| hb_HHasKey( h, xKey ) } ) + "," + ;
           KeyProbe( {|| hb_HPos( h, xKey ) } ) + "," + ;
           KeyProbe( {|| hb_HGetDef( h, xKey, "d" ) } )
   NEXT

   RETURN c

STATIC FUNCTION KeyProbe( bBlock )

   LOCAL cResult, oError

   BEGIN SEQUENCE WITH {| e | Break( e ) }
      cResult := V2S( Eval( bBlock ) )
   RECOVER USING oError
      cResult := "E" + hb_ntos( oError:subCode )
   END SEQUENCE

   RETURN cResult

/* release of very deep chains of hashes and arrays, it was recursive
   and exhausted C stack */
STATIC FUNCTION THDeepRelease( nDepth )

   LOCAL h, t, c

   h := DeepChain( nDepth )
   c := iif( Len( h ) == 1, "OK", "bad" )
   /* the previous chain is released here */
   h := { "x" => DeepChain( nDepth ), "y" => DeepChain( nDepth ), "z" => 1 }
   hb_HDel( h, "x" )
   c += "/" + hb_ntos( Len( h ) )
   hb_HClear( h )
   c += "/" + hb_ntos( Len( h ) )
   t := { DeepChain( nDepth ), 2 }
   t[ 1 ] := NIL
   hb_gcAll( .T. )
   c += "/" + iif( t[ 2 ] == 2, "OK", "bad" )

   RETURN c + "/" + DefaultChain( nDepth )

/* chain of hashes and arrays in default values of hashes */
STATIC FUNCTION DefaultChain( nDepth )

   LOCAL h := { => }, node := h, i

   FOR i := 1 TO nDepth
      hb_HDefault( node, iif( i % 2 == 0, { => }, { { => } } ) )
      node := hb_HDefault( node )
      IF HB_ISARRAY( node )
         node := node[ 1 ]
      ENDIF
   NEXT

   RETURN iif( HB_ISHASH( node ) .AND. Len( h ) == 0, "OK", "bad" )

STATIC FUNCTION DeepChain( nDepth )

   LOCAL h := { => }, node := h, i

   FOR i := 1 TO nDepth
      node[ "n" ] := iif( i % 2 == 0, { NIL }, { "v" => i } )
      node := node[ "n" ]
      IF HB_ISARRAY( node )
         node[ 1 ] := { => }
         node := node[ 1 ]
      ENDIF
   NEXT

   RETURN h

/* clone of very deep chain of hashes and arrays with reference to the
   first hash at the end, it was recursive and exhausted C stack */
STATIC FUNCTION THDeepClone( nDepth )

   LOCAL h := { => }, g, a, node

   DeepFill( h, nDepth )
   DeepBottom( h )[ "back" ] := h
   g := hb_HClone( h )
   node := DeepBottom( g )
   a := AClone( { h, h } )

   RETURN hb_ntos( DeepWalkAny( g ) ) + "/" + node[ "fim" ] + "/" + ;
          V2S( node[ "back" ] == g ) + "/" + V2S( node[ "back" ] == h ) + "/" + ;
          V2S( a[ 1 ] == a[ 2 ] ) + "/" + V2S( a[ 1 ] == h )

STATIC FUNCTION DeepWalkAny( node )

   LOCAL n := 0

   DO WHILE HB_ISHASH( node ) .AND. !( "fim" $ node )
      node := node[ "n" ]
      IF HB_ISARRAY( node )
         node := node[ 1 ]
      ENDIF
      n++
   ENDDO

   RETURN n

/* serialization of very deep chain and deserialization of deeply nested
   data (e.g. from network), it was recursive and exhausted C stack */
STATIC FUNCTION THDeepSerial( nDepth )

   LOCAL h := { => }, c

   DeepFill( h, nDepth )
   c := hb_ntos( DeepWalkAny( hb_Deserialize( hb_Serialize( h ) ) ) )
   c += "/" + hb_ntos( DeepWalkAny( hb_Deserialize( hb_Serialize( h, HB_SERIALIZE_IGNOREREF ) ) ) )
   /* nested arrays in Harbour and xHarbour formats */
   c += "/" + ArrayDepth( hb_Deserialize( Replicate( Chr( 14 ) + Chr( 1 ), nDepth ) + Chr( 0 ) ) )
   c += "/" + ArrayDepth( hb_Deserialize( Replicate( "A" + Replicate( Chr( 0 ), 7 ) + Chr( 1 ), nDepth ) + "Z" ) )

   RETURN c

STATIC FUNCTION ArrayDepth( x )

   LOCAL c := ValType( x ), n := 0

   DO WHILE HB_ISARRAY( x ) .AND. Len( x ) > 0
      x := x[ 1 ]
      n++
   ENDDO

   RETURN c + hb_ntos( n )

/* cyclic references are stored as NIL when references are ignored */
STATIC FUNCTION THSerialCycle()

   LOCAL a := { 1, NIL, "x" }, h := { "a" => 1 }, y

   a[ 2 ] := a
   h[ "self" ] := h
   h[ "arr" ] := a
   y := hb_Deserialize( hb_Serialize( h ) )

   RETURN hb_ValToExp( hb_Deserialize( hb_Serialize( h, HB_SERIALIZE_IGNOREREF ) ) ) + "/" + ;
          V2S( y[ "self" ] == y ) + "/" + V2S( y[ "arr" ][ 2 ] == y[ "arr" ] )

/* corrupted data with lengths bigger then the data, the counter of items
   could overflow */
STATIC FUNCTION THSerialBadLen()

   LOCAL cXhb := "A" + Replicate( Chr( 255 ), 8 ) + "A" + Replicate( Chr( 0 ), 7 ) + Chr( 2 ) + "ZZ"
   LOCAL cHb := Chr( 16 ) + Replicate( Chr( 255 ), 4 ) + Chr( 16 ) + Chr( 2 ) + Replicate( Chr( 0 ), 5 )

   RETURN ValType( hb_Deserialize( cXhb ) ) + ValType( hb_Deserialize( cHb ) )

/* JSON of very deep chain with reference to the first hash at the end
   and deeply nested JSON, it was recursive and exhausted C stack */
STATIC FUNCTION THDeepJson( nDepth )

   LOCAL h := { => }, c, x := NIL

   DeepFill( h, nDepth )
   DeepBottom( h )[ "back" ] := h
   c := hb_jsonEncode( h )
   hb_jsonDecode( c, @x )
   c := hb_ntos( DeepWalkAny( x ) ) + "/" + V2S( DeepBottom( x )[ "back" ] )
   c += "/" + hb_ntos( hb_jsonDecode( Replicate( "[", nDepth ) + "1" + Replicate( "]", nDepth ), @x ) )
   c += "/" + hb_ntos( hb_jsonDecode( Replicate( '{"a":', nDepth ) + "1" + Replicate( "}", nDepth ), @x ) )
   c += "/" + hb_ntos( hb_jsonDecode( Replicate( "[", nDepth ), @x ) )

   RETURN c

/* hb_ValToExp() of very deep chain with reference to the first hash,
   it was recursive and created full path for each array and hash */
STATIC FUNCTION THDeepValToExp( nDepth )

   LOCAL h := { => }, g := { => }, c

   DeepFill( h, nDepth )
   DeepBottom( h )[ "back" ] := h
   c := hb_ValToExp( h )
   DeepFill( g, 200 )
   DeepBottom( g )[ "back" ] := g

   RETURN iif( Left( c, 15 ) == "__itemSetRef( {", "OK", "bad" ) + "/" + ;
          iif( Right( c, 12 ) == '"back"},}} )', "OK", "bad" ) + "/" + ;
          V2S( hb_ValToExp( &( hb_ValToExp( g ) ) ) == hb_ValToExp( g ) )
