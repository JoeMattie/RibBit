#include "songfile/storage/FileNames.h"

namespace iconsequence {
bool isSameFileName(std::string_view one, std::string_view other)
{
    return withSmallLetters(one) == withSmallLetters(other);
}
} // namespace iconsequence
