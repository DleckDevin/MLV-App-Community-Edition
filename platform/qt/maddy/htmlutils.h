/*
 * This project is licensed under the MIT license. For more information see the
 * LICENSE file.
 */
#pragma once

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>

namespace maddy {

inline bool
isKnownHtmlEntity(const std::string& value, std::size_t offset)
{
  static const char* entities[] = {
    "&amp;", "&lt;", "&gt;", "&quot;", "&#39;"
  };

  for (const char* entity : entities)
  {
    const std::string candidate(entity);
    if (value.compare(offset, candidate.size(), candidate) == 0)
    {
      return true;
    }
  }

  return false;
}

inline std::string
EscapeHtmlText(const std::string& value)
{
  std::string escaped;
  escaped.reserve(value.size());

  for (std::size_t i = 0; i < value.size(); ++i)
  {
    const char character = value[i];
    if (character == '&')
    {
      if (isKnownHtmlEntity(value, i))
      {
        escaped += '&';
      }
      else
      {
        escaped += "&amp;";
      }
    }
    else if (character == '<')
    {
      escaped += "&lt;";
    }
    else if (character == '>')
    {
      escaped += "&gt;";
    }
    else
    {
      escaped += character;
    }
  }

  return escaped;
}

inline std::string
EscapeHtmlAttribute(const std::string& value)
{
  std::string escaped;
  escaped.reserve(value.size());

  for (std::size_t i = 0; i < value.size(); ++i)
  {
    const char character = value[i];
    if (character == '&')
    {
      if (isKnownHtmlEntity(value, i))
      {
        escaped += '&';
      }
      else
      {
        escaped += "&amp;";
      }
    }
    else if (character == '<')
    {
      escaped += "&lt;";
    }
    else if (character == '>')
    {
      escaped += "&gt;";
    }
    else if (character == '"')
    {
      escaped += "&quot;";
    }
    else if (character == '\'')
    {
      escaped += "&#39;";
    }
    else
    {
      escaped += character;
    }
  }

  return escaped;
}

inline bool
IsSafeUrl(const std::string& value)
{
  if (value.empty() || value.compare(0, 2, "//") == 0)
  {
    return false;
  }

  for (unsigned char character : value)
  {
    if (character <= 0x20 || character == '<' || character == '>' ||
        character == '"' || character == '\'')
    {
      return false;
    }
  }

  if (value.compare(0, 2, ":/") == 0)
  {
    return true;
  }

  const std::size_t colon = value.find(':');
  const std::size_t separator = value.find_first_of("/?#");
  if (colon == std::string::npos || (separator != std::string::npos && colon > separator))
  {
    return true;
  }

  std::string scheme = value.substr(0, colon);
  std::transform(
    scheme.begin(),
    scheme.end(),
    scheme.begin(),
    [](unsigned char character) { return static_cast<char>(std::tolower(character)); }
  );

  return scheme == "http" || scheme == "https" || scheme == "mailto" || scheme == "qrc";
}

template <typename Callback>
inline std::string
ReplaceRegexMatches(const std::string& value, const std::regex& expression, Callback callback)
{
  std::string result;
  std::size_t lastPosition = 0;

  for (std::sregex_iterator iterator(value.begin(), value.end(), expression), end;
       iterator != end;
       ++iterator)
  {
    const std::smatch& match = *iterator;
    const std::size_t position = static_cast<std::size_t>(match.position());
    result.append(value, lastPosition, position - lastPosition);
    result += callback(match);
    lastPosition = position + static_cast<std::size_t>(match.length());
  }

  result.append(value, lastPosition, value.size() - lastPosition);
  return result;
}

} // namespace maddy
