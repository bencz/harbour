/*
 * hb_ValToExp(), hb_CStr()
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

FUNCTION hb_CStr( xVal )

   LOCAL v := ValType( xVal )

   SWITCH v
   CASE "C"
   CASE "M" ; RETURN xVal
   CASE "N" ; RETURN Str( xVal )
   CASE "D" ; RETURN iif( Empty( xVal ), "0d00000000", "0d" + DToS( xVal ) )
   CASE "T" ; RETURN 't"' + hb_TSToStr( xVal, .T. ) + '"'
   CASE "L" ; RETURN iif( xVal, ".T.", ".F." )
   CASE "S" ; RETURN "@" + xVal:name + "()"
   CASE "B" ; RETURN "{|| ... }"
   CASE "O" ; RETURN "{ " + xVal:className() + " Object }"
   CASE "A" ; RETURN "{ Array of " + hb_ntos( Len( xVal ) ) + " Items }"
   CASE "H" ; RETURN "{ Hash of " + hb_ntos( Len( xVal ) ) + " Items }"
   CASE "P" ; RETURN "<pointer>"
   OTHERWISE
      IF xVal == NIL
         RETURN "NIL"
      ENDIF
   ENDSWITCH

   RETURN "???:" + v

FUNCTION hb_ValToExp( xVal, lRaw )

   RETURN s_valToExp( xVal, hb_defaultValue( lRaw, .F. ) )

/* Arrays, hashes and objects are converted in a loop instead of recursive
   calls, so deeply nested items do not exhaust C stack. For each of them
   only its parent and the index or key in the parent are remembered,
   the full path is created only when it's needed for repeated references
   and objects. */

#define F_VALUE   1
#define F_TYPE    2
#define F_ID      3
#define F_INDEX   4
#define F_LEN     5
#define F_IVARS   6
#define F_CLASS   7

STATIC FUNCTION s_valToExp( xVal, lRaw )

   LOCAL aStack, aFrame, hRefs, cOut, cRefs, cObjs, cKey, cPath, aIVar, nIndex

   IF !( ValType( xVal ) $ "AHO" )
      RETURN s_valToExpItem( xVal )
   ENDIF

   aStack := {}
   hRefs := { => }
   cOut := cRefs := ""

   s_valToExpOpen( xVal, NIL, NIL, lRaw, aStack, hRefs, @cOut, @cRefs )

   DO WHILE ! Empty( aStack )
      aFrame := ATail( aStack )
      IF aFrame[ F_TYPE ] == "}"
         /* end of object instance variable */
         cOut += "}"
         ASize( aStack, Len( aStack ) - 1 )
      ELSEIF aFrame[ F_INDEX ] < aFrame[ F_LEN ]
         nIndex := ++aFrame[ F_INDEX ]
         SWITCH aFrame[ F_TYPE ]
         CASE "H"
            cKey := s_valToExpItem( hb_HKeyAt( aFrame[ F_VALUE ], nIndex ) )
            cOut += iif( nIndex == 1, "", ", " ) + cKey + "=>"
            s_valToExpOpen( hb_HValueAt( aFrame[ F_VALUE ], nIndex ), aFrame[ F_ID ], cKey, ;
                            lRaw, aStack, hRefs, @cOut, @cRefs )
            EXIT
         CASE "I"
            aIVar := aFrame[ F_IVARS ][ nIndex ]
            cOut += iif( nIndex == 1, '{"', ', {"' ) + aIVar[ 1 ] + '", '
            AAdd( aStack, { NIL, "}" } )
            s_valToExpOpen( aIVar[ 2 ], aFrame[ F_ID ], hb_ntos( nIndex ) + ",2", ;
                            lRaw, aStack, hRefs, @cOut, @cRefs )
            EXIT
         OTHERWISE
            cOut += iif( nIndex == 1, "", ", " )
            s_valToExpOpen( aFrame[ F_VALUE ][ nIndex ], aFrame[ F_ID ], hb_ntos( nIndex ), ;
                            lRaw, aStack, hRefs, @cOut, @cRefs )
         ENDSWITCH
      ELSE
         cOut += "}"
         IF aFrame[ F_CLASS ] != NIL
            cPath := s_valToExpPath( hRefs, aFrame[ F_ID ] )
            cObjs := iif( cObjs == NIL, "", cObjs + "," ) + ;
                     '{"' + aFrame[ F_CLASS ] + '",' + ;
                     iif( cPath == "", "", "{" + cPath + "}" ) + "}"
         ENDIF
         ASize( aStack, Len( aStack ) - 1 )
      ENDIF
   ENDDO

   IF ! Empty( cRefs )
      cOut := "__itemSetRef( " + cOut + ", {" + cRefs + "} )"
   ENDIF
   IF ! Empty( cObjs )
      cOut := iif( lRaw, "__itemSetObjRaw( ", ;
                         "__itemSetObj( " ) + cOut + ", {" + cObjs + "} )"
   ENDIF

   RETURN cOut

/* starts conversion of item, arrays, hashes and objects are added to
   aStack, their items are converted later */
STATIC PROCEDURE s_valToExpOpen( xVal, xParent, cStep, lRaw, aStack, hRefs, cOut, cRefs )

   LOCAL v := ValType( xVal ), xId, cClass, aIVars

   IF !( v == "A" .OR. v == "H" .OR. v == "O" )
      cOut += s_valToExpItem( xVal )
      RETURN
   ENDIF

   IF v == "O"
      cClass := xVal:className()
   ENDIF

   xId := __vmItemID( xVal )
   IF xId $ hRefs
      IF !( cRefs == "" )
         cRefs += ","
      ENDIF
      cRefs += "{{" + s_valToExpSite( hRefs, xParent, cStep ) + "}," + ;
               iif( hRefs[ xId ][ 1 ] == NIL, "", "{" + s_valToExpPath( hRefs, xId ) + "}" ) + "}"
      cOut += "NIL"
      RETURN
   ENDIF
   hRefs[ xId ] := { xParent, cStep }

   IF v == "H" .AND. Empty( xVal )
      cOut += "{=>}"
      RETURN
   ENDIF

   cOut += "{"
   IF ! lRaw .AND. v == "O"
      aIVars := __objGetIVars( xVal )
      AAdd( aStack, { xVal, "I", xId, 0, Len( aIVars ), aIVars, cClass } )
   ELSE
      AAdd( aStack, { xVal, iif( v == "H", "H", "A" ), xId, 0, Len( xVal ), NIL, cClass } )
   ENDIF

   RETURN

/* returns path of array, hash or object, i.e. indexes and keys from
   the outer item separated by commas */
STATIC FUNCTION s_valToExpPath( hRefs, xId )

   LOCAL aSteps := {}, aRef := hRefs[ xId ], cPath := "", n

   DO WHILE aRef[ 1 ] != NIL
      AAdd( aSteps, aRef[ 2 ] )
      aRef := hRefs[ aRef[ 1 ] ]
   ENDDO
   FOR n := Len( aSteps ) TO 1 STEP -1
      cPath += aSteps[ n ] + iif( n > 1, ",", "" )
   NEXT

   RETURN cPath

/* returns path of item with given index or key in xParent */
STATIC FUNCTION s_valToExpSite( hRefs, xParent, cStep )

   LOCAL cPath := s_valToExpPath( hRefs, xParent )

   RETURN iif( cPath == "", cStep, cPath + "," + cStep )

STATIC FUNCTION s_valToExpItem( xVal )

   LOCAL v := ValType( xVal )

   SWITCH v
   CASE "C"
   CASE "M" ; RETURN hb_StrToExp( xVal )
   CASE "N" ; RETURN hb_ntos( xVal )
   CASE "D" ; RETURN iif( Empty( xVal ), "0d00000000", "0d" + DToS( xVal ) )
   CASE "T" ; RETURN 't"' + hb_TSToStr( xVal, .T. ) + '"'
   CASE "L" ; RETURN iif( xVal, ".T.", ".F." )
   CASE "S" ; RETURN "@" + xVal:name + "()"
   CASE "P" ; RETURN "<pointer>"
   CASE "B" ; RETURN "{|| ... }"
   ENDSWITCH

   RETURN iif( xVal == NIL, "NIL", "???:" + v )

FUNCTION __itemSetRef( xVal, aRefs )

   LOCAL aRef

   FOR EACH aRef in aRefs
      xVal[ hb_ArrayToParams( aRef[ 1 ] ) ] := ;
         iif( aRef[ 2 ] == NIL, xVal, xVal[ hb_ArrayToParams( aRef[ 2 ] ) ] )
   NEXT

   RETURN xVal

FUNCTION __itemSetObj( xVal, aObjs )

   LOCAL aRef

   FOR EACH aRef in aObjs
      __objRestoreIVars( iif( aRef[ 2 ] == NIL, xVal, ;
                              xVal[ hb_ArrayToParams( aRef[ 2 ] ) ] ), aRef[ 1 ] )
   NEXT

   RETURN xVal

FUNCTION __itemSetObjRaw( xVal, aObjs )

   LOCAL aRef

   FOR EACH aRef in aObjs
      __objSetClass( iif( aRef[ 2 ] == NIL, xVal, ;
                          xVal[ hb_ArrayToParams( aRef[ 2 ] ) ] ), aRef[ 1 ] )
   NEXT

   RETURN xVal
