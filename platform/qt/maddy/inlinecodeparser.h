/*
 * This project is licensed under the MIT license. For more information see the
 * LICENSE file.
 */
#pragma once

// -----------------------------------------------------------------------------

#include <string>
#include <regex>

#include "maddy/lineparser.h"
#include "maddy/htmlutils.h"

// -----------------------------------------------------------------------------

namespace maddy {

// -----------------------------------------------------------------------------

/**
 * InlineCodeParser
 *
 * @class
 */
class InlineCodeParser : public LineParser
{
public:
  /**
   * Parse
   *
   * From Markdown: `text `some code``
   *
   * To HTML: `text <code>some code</code>`
   *
   * @method
   * @param {std::string&} line The line to interpret
   * @return {void}
   */
  void
  Parse(std::string& line) override
  {
    static std::regex re("`([^`]*)`");

    line = ReplaceRegexMatches(
      line,
      re,
      [](const std::smatch& match)
      {
        return "<code>" + EscapeHtmlText(match[1].str()) + "</code>";
      }
    );
  }
}; // class InlineCodeParser

// -----------------------------------------------------------------------------

} // namespace maddy
