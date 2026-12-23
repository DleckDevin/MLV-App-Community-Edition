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
 * LinkParser
 *
 * Has to be used after the `ImageParser`.
 *
 * @class
 */
class LinkParser : public LineParser
{
public:
  /**
   * Parse
   *
   * From Markdown: `[text](http://example.com)`
   *
   * To HTML: `<a href="http://example.com">text</a>`
   *
   * @method
   * @param {std::string&} line The line to interpret
   * @return {void}
   */
  void
  Parse(std::string& line) override
  {
    static std::regex re("\\[([^\\]]*)\\]\\(([^\\]]*)\\)");

    line = ReplaceRegexMatches(
      line,
      re,
      [](const std::smatch& match)
      {
        if (!IsSafeUrl(match[2].str()))
        {
          return EscapeHtmlText(match.str());
        }

        return "<a href=\"" + EscapeHtmlAttribute(match[2].str()) +
               "\">" + EscapeHtmlText(match[1].str()) + "</a>";
      }
    );
  }
}; // class LinkParser

// -----------------------------------------------------------------------------

} // namespace maddy
