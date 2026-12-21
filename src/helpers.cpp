#include "scratch.hpp"

#include <climits>

namespace
{
    bool isSpace(const char c)
    {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
    }

    int toInt(const String &token) // a whole number with an optional sign, in the range of int
    {
        std::size_t i = 0;
        bool negative = false;
        long long int value = 0;

        if (token[i] == '+' || token[i] == '-') {
            negative = (token[i] == '-');
            i++;
        }
        if (i == token.size())
            throw std::invalid_argument{ token };
        for (; i < token.size(); i++) {
            if (token[i] < '0' || token[i] > '9')
                throw std::invalid_argument{ token };
            value = value * 10 + (token[i] - '0');
            if (value > static_cast<long long int>(INT_MAX) + 1)
                throw std::invalid_argument{ token };
        }
        if (negative)
            value = -value;
        if (value < INT_MIN || value > INT_MAX)
            throw std::invalid_argument{ token };
        return static_cast<int>(value);
    }
}

Array<int> IntegerHelper::scanIntegers(const String &str)
{
    Array<int> nums{ };
    std::size_t i = 0;

    for (;;) {
        while (i < str.size() && isSpace(str[i]))
            i++;
        if (i == str.size())
            break;
        const std::size_t start = i;
        while (i < str.size() && !isSpace(str[i]))
            i++;
        nums.push_back(toInt(str.substr(start, i - start)));
    }
    return nums;
}

String IntegerHelper::showIntegers(const Array<int> &nums)
{
    const std::size_t l = nums.size();
    if (l == 0)
        return std::string{ "" };
    else {
        std::stringstream ss{ };
        ss << nums[0];
        for (std::size_t i = 1; i < l; i++)
            ss << ' ' << nums[i];
        return ss.str();
    }
}

String StringHelper::trim(const String &str)
{
    std::size_t begin = 0, end = str.size();

    while (begin < end && isSpace(str[begin]))
        begin++;
    while (end > begin && isSpace(str[end - 1]))
        end--;
    return str.substr(begin, end - begin);
}

LineReader::LineReader(std::istream &in)
    : in{ in }, first{ }, first_pending{ false }, utf16{ false }, count{ 0 }
{
    first_pending = static_cast<bool>(std::getline(in, first));
    if (first.compare(0, 3, "\xEF\xBB\xBF") == 0)
        first.erase(0, 3);
    else if (first.compare(0, 2, "\xFF\xFE") == 0 || first.compare(0, 2, "\xFE\xFF") == 0)
        utf16 = true;
}

bool LineReader::isUtf16() const
{
    return utf16;
}

bool LineReader::next(String &line)
{
    if (first_pending) {
        first_pending = false;
        line = first;
    }
    else if (count == 0 || !std::getline(in, line)) // count == 0: the file is empty
        return false;
    count++;
    line = StringHelper::trim(line);
    return true;
}

int LineReader::number() const
{
    return count;
}

String scratch::askFileName(const char *const prompt)
{
    String line{ };

    std::cout << prompt;
    std::cout.flush();
    std::getline(std::cin, line);
    line = StringHelper::trim(line);
    if (line.size() >= 2 && (line.front() == '"' || line.front() == '\'') && line.back() == line.front())
        line = line.substr(1, line.size() - 2);
    return line;
}
