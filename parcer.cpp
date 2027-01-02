#include <vector>
#include <string>
#include <cstddef>
#include <limits>
#include <utility>
enum class parseStatus
{
    COMPLETE,
    INCOMPLETE,
    INVALID
};
struct parseResult
{
    parseStatus status = parseStatus::INCOMPLETE;
    std::vector<std::string> args = {};
    std::size_t bytes_consumed = 0;
};
parseStatus parse_length(const std::string &input,
                         std::size_t &cursor,
                         std::size_t &length)
{
    std::size_t i = cursor;
    std::size_t number = 0;

    constexpr std::size_t MAX = std::numeric_limits<std::size_t>::max();

    if (i >= input.size())
    {
        return parseStatus::INCOMPLETE;
    }

    while (i < input.size() && input[i] != '\r')
    {
        if (input[i] < '0' || input[i] > '9')
        {
            return parseStatus::INVALID;
        }

        std::size_t digit = input[i] - '0';

        if (number > (MAX - digit) / 10)
        {
            return parseStatus::INVALID;
        }

        number = number * 10 + digit;
        i++;
    }
    if (i == cursor)
    {
        return parseStatus::INVALID;
    }

    if (input.size() - i < 2)
    {
        return parseStatus::INCOMPLETE;
    }

    if (input[i + 1] != '\n')
    {
        return parseStatus::INVALID;
    }

    cursor = i + 2;
    length = number;

    return parseStatus::COMPLETE;
}
parseStatus parse_bulk_string(
                                const std::string& input,
                                std::size_t& cursor,
                                std::string& value
)
{
    std::size_t i = cursor;

    std::size_t payload_length = 0;

    if (i >= input.size())
    {
        return parseStatus::INCOMPLETE;
    }

    if(input[i] != '$')
    {
        return parseStatus::INVALID;
    }

    i++;

    parseStatus len_status = parse_length(input , i , payload_length);

    if(len_status != parseStatus::COMPLETE){
        return len_status;
    }

    if(payload_length > input.size() - i)
    {
        return parseStatus::INCOMPLETE;
    }

    std::size_t payload_end = i + payload_length;

    std::size_t remaining = input.size() - payload_end;

    if (remaining < 1)
    {
        return parseStatus::INCOMPLETE;
    }

    if (input[payload_end] != '\r')
    {
        return parseStatus::INVALID;
    }

    if (remaining < 2)
    {
        return parseStatus::INCOMPLETE;
    }

    if (input[payload_end + 1] != '\n')
    {
        return parseStatus::INVALID;
    }
    
    cursor = payload_end + 2;
    value = input.substr(i, payload_length);
    return parseStatus::COMPLETE;
}
parseResult parse_array(const std::string& input)
{
    parseResult result;
    parseResult invalidResult = {parseStatus::INVALID , {} , 0};
    parseResult incompleteResult = {parseStatus::INCOMPLETE , {} , 0};
    std::size_t cursor = 0;
    std::size_t array_length = 0;
    if(input.empty())
    {
        return result;
    }
    if(input[cursor] != '*')
    {
        return invalidResult;
    }
    cursor++;
    parseStatus len_status = parse_length(input , cursor , array_length);

    if(len_status != parseStatus::COMPLETE)
    {
        result.status = len_status;
        return result;
    }
    if(array_length == 0)
    {
        result.status = parseStatus::INVALID;
        return result;
    }
    while(result.args.size() < array_length)
    {
        std::string value;
        parseStatus bulk_status = parse_bulk_string(input , cursor , value);
        if(bulk_status == parseStatus::INVALID)
        {
            return invalidResult;
        }
        else if(bulk_status == parseStatus::INCOMPLETE)
        {
            return incompleteResult;
        }
        result.args.push_back(std::move(value));
    }
    result.status = parseStatus::COMPLETE;
    result.bytes_consumed = cursor;
    return result;
}