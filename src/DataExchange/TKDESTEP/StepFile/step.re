// This file is part of Open CASCADE Technology software library.
// This library is free software; you can redistribute it and/or modify it under
// the terms of the GNU Lesser General Public License version 2.1 as published
// by the Free Software Foundation, with special exception defined in the file
// OCCT_LGPL_EXCEPTION.txt. Consult the file LICENSE_LGPL_21.txt included in OCCT
// distribution for complete text of the license and disclaimer of any warranty.

#include <step.tab.hxx>
#include <Standard_Failure.hxx>

namespace
{
using Token = step::parser::token;
}

step::scanner::scanner(StepFile_ReadData* theDataModel,
                       const std::array<std::string_view, 3>& thePieces)
    : stepFlexLexer(nullptr, nullptr), myDataModel(theDataModel), myPieces(thePieces)
{
  myCursor = myLimit = "";
}

int step::scanner::lex(step::parser::semantic_type* theValue)
{
  return myCursor == nullptr ? lexFlex(theValue) : lexBuffer();
}

int step::scanner::emitText(const char* theStart, Interface_ParamType theType, int theToken)
{
  myToken.assign(theStart, myCursor);
  myDataModel->CreateNewText(myToken.c_str(), static_cast<int>(myToken.size()));
  if (theToken == Token::QUID)
  {
    myDataModel->SetTypeArg(theType);
  }
  return theToken;
}

int step::scanner::lexBuffer()
{
  for (;;)
  {
    while (myCursor == myLimit)
    {
      if (myPiece == myPieces.size())
      {
        return 0;
      }
      const auto aPiece = myPieces[myPiece++];
      if (!aPiece.empty())
      {
        myCursor = aPiece.data();
        myLimit = myCursor + aPiece.size();
      }
    }

    const char* aStart = myCursor;
    const char* aMarker;
    /*!re2c
      re2c:api = generic;
      re2c:api:style = free-form;
      re2c:yyfill:enable = 0;
      re2c:eof = 0;
      re2c:YYCTYPE = "unsigned char";
      re2c:YYPEEK = "myCursor < myLimit ? static_cast<unsigned char>(*myCursor) : 0";
      re2c:YYSKIP = "++myCursor;";
      re2c:YYBACKUP = "aMarker = myCursor;";
      re2c:YYRESTORE = "myCursor = aMarker;";
      re2c:YYLESSTHAN = "myCursor == myLimit";

      digit = [0-9];
      ident = "#" digit+;
      word = [a-zA-Z0-9_]+;
      real = [-+.0-9] [.0-9]+;

      $              { continue; }
      [ \t\r\x00]+   { continue; }
      "\n"           { ++yylineno; continue; }
      "/*" {
        const auto aRest = std::string_view(myCursor, myLimit - myCursor);
        const auto anEnd = aRest.find("*/");
        if (anEnd == std::string_view::npos)
        {
          throw Standard_Failure("Unterminated STEP comment");
        }
        for (size_t i = 0; i < anEnd; ++i)
        {
          yylineno += myCursor[i] == '\n';
        }
        myCursor += anEnd + 2;
        continue;
      }
      "'" {
        // The Flex text state closes on a quote followed by a comma or right parenthesis.
        while (myCursor != myLimit)
        {
          const char c = *myCursor++;
          yylineno += c == '\n';
          if (c != '\'')
          {
            continue;
          }
          const char* aNext = myCursor;
          while (aNext != myLimit && (*aNext == ' ' || *aNext == '\r' || *aNext == '\n'))
          {
            ++aNext;
          }
          if (aNext != myLimit && (*aNext == ',' || *aNext == ')'))
          {
            return emitText(aStart, Interface_ParamText, Token::QUID);
          }
        }
        throw Standard_Failure("Unterminated STEP text");
      }
      ident [ \t]* "=" {
        --myCursor;
        while (myCursor[-1] == ' ' || myCursor[-1] == '\t')
        {
          --myCursor;
        }
        return emitText(aStart, Interface_ParamIdent, Token::ENTITY);
      }
      ident                       { return emitText(aStart, Interface_ParamIdent, Token::IDENT); }
      [-+0-9] digit*              { return emitText(aStart, Interface_ParamInteger, Token::QUID); }
      real ([Ee] [-+0-9] digit*)?  { return emitText(aStart, Interface_ParamReal, Token::QUID); }
      '"' [0-9A-Fa-f]+ '"'        { return emitText(aStart, Interface_ParamHexa, Token::QUID); }
      "."* word "."               { return emitText(aStart, Interface_ParamEnum, Token::QUID); }
      "$"                         { return emitText(aStart, Interface_ParamVoid, Token::QUID); }
      "(" | ")" | "=" | ";" | "/" { return *aStart; }
      ","                         { myDataModel->PrepareNewArg(); return ','; }

      [iI][sS][oO] [0-9-]* ";"      { return Token::STEP; }
      [sS][tT][eE][pP] ";"          { return Token::STEP; }
      [hH][eE][aA][dD][eE][rR] ";"  { return Token::HEADER; }
      [eE][nN][dD][sS][eE][cC] ";"  { return Token::ENDSEC; }
      [dD][aA][tT][aA] ";"          { return Token::DATA; }
      [eE][nN][dD][sS][tT][eE][pP] ";" [^\n]* { return Token::ENDSTEP; }
      [eE][nN][dD] "-" [iI][sS][oO] [0-9-]* ";" { return Token::ENDSTEP; }
      "&" [sS][cC][oO][pP][eE]       { return Token::SCOPE; }
      [eE][nN][dD][sS][cC][oO][pP][eE] { return Token::ENDSCOPE; }
      "!"? word                    { return emitText(aStart, Interface_ParamMisc, Token::TYPE); }
      *                            { return emitText(aStart, Interface_ParamMisc, Token::QUID); }
    */
  }
}
