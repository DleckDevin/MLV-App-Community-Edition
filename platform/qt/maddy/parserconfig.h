/*
 * This project is licensed under the MIT license. For more information see the
 * LICENSE file.
 */
#pragma once

// -----------------------------------------------------------------------------

#include <cstddef>

namespace maddy {

// -----------------------------------------------------------------------------

/**
 * ParserConfig
 *
 * @class
 */
struct ParserConfig
{
  bool isEmphasizedParserEnabled;
  bool isHTMLWrappedInParagraph;
  std::size_t maxNestingDepth;
  std::size_t maxLineLength;

  ParserConfig()
    : isEmphasizedParserEnabled(true)
    , isHTMLWrappedInParagraph(true)
    , maxNestingDepth(64)
    , maxLineLength(1024 * 1024)
  {}
}; // class ParserConfig

// -----------------------------------------------------------------------------

} // namespace maddy
