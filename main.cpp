#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace {
bool parseOffset(const std::string& text, std::size_t& value) {
    try {
        std::size_t used = 0;
        const auto parsed = std::stoull(text, &used, 0);
        if (used != text.size() || parsed > std::numeric_limits<std::size_t>::max()) return false;
        value = static_cast<std::size_t>(parsed);
        return true;
    } catch (const std::invalid_argument&) { return false; }
      catch (const std::out_of_range&) { return false; }
}

bool parseHex(const std::string& text, std::vector<std::uint8_t>& bytes) {
    std::string digits;
    for (unsigned char c : text) if (!std::isspace(c) && c != ',') digits.push_back(static_cast<char>(c));
    if (digits.empty() || digits.size() % 2 != 0) return false;
    for (std::size_t i = 0; i < digits.size(); i += 2) {
        try {
            std::size_t used = 0;
            const auto v = std::stoul(digits.substr(i, 2), &used, 16);
            if (used != 2 || v > 255) return false;
            bytes.push_back(static_cast<std::uint8_t>(v));
        } catch (const std::invalid_argument&) { return false; }
          catch (const std::out_of_range&) { return false; }
    }
    return true;
}

void dump(const std::vector<std::uint8_t>& data, std::size_t start, std::size_t count = 256) {
    const std::size_t end = std::min(data.size(), start + std::min(count, data.size() - start));
    for (std::size_t row = start; row < end; row += 16) {
        std::cout << std::hex << std::setw(8) << std::setfill('0') << row << "  ";
        const auto rowEnd = std::min(end, row + 16);
        for (std::size_t i = row; i < row + 16; ++i) {
            if (i < rowEnd) std::cout << std::setw(2) << static_cast<unsigned>(data[i]) << ' ';
            else std::cout << "   ";
        }
        std::cout << " |";
        for (std::size_t i = row; i < rowEnd; ++i) {
            const auto c = data[i];
            std::cout << (c >= 32 && c <= 126 ? static_cast<char>(c) : '.');
        }
        std::cout << "|\n";
    }
    std::cout << std::dec << std::setfill(' ');
}

void help() {
    std::cout << "Commands: dump [offset], goto <offset>, edit <offset> <hex-byte>,\n"
                 "          search <hex-bytes>, undo, save-as <path>, help, quit\n"
                 "Offsets accept decimal or 0x-prefixed hexadecimal. Bytes: e.g. DE AD BE EF.\n";
}
}

int main(int argc, char** argv) {
    if (argc == 2 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) {
        help();
        return 0;
    }
    if (argc != 2) {
        std::cerr << "Usage: hexedit <file>\n";
        return 2;
    }
    const std::string source = argv[1];
    std::ifstream input(source, std::ios::binary);
    if (!input) { std::cerr << "Cannot open input file: " << source << '\n'; return 1; }
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(input)), {});
    if (input.bad()) { std::cerr << "Failed while reading input file.\n"; return 1; }

    std::vector<std::pair<std::size_t, std::uint8_t>> undo;
    std::size_t cursor = 0;
    std::cout << "Loaded " << data.size() << " bytes. Type 'help' for commands.\n";
    std::string line;
    while (std::cout << "hexedit> " && std::getline(std::cin, line)) {
        std::istringstream command(line);
        std::string op;
        command >> op;
        if (op.empty()) continue;
        if (op == "quit" || op == "q") break;
        if (op == "help") { help(); continue; }
        if (op == "dump") {
            std::string arg;
            std::size_t start = cursor;
            if (command >> arg && !parseOffset(arg, start)) { std::cout << "Invalid offset.\n"; continue; }
            if (start > data.size()) { std::cout << "Offset is beyond end of file.\n"; continue; }
            dump(data, start);
        } else if (op == "goto") {
            std::string arg;
            if (!(command >> arg) || !parseOffset(arg, cursor) || cursor > data.size()) {
                std::cout << "Usage: goto <valid offset>\n"; continue;
            }
            std::cout << "Cursor at 0x" << std::hex << cursor << std::dec << '\n';
        } else if (op == "edit") {
            std::string off, byte;
            std::size_t pos;
            std::vector<std::uint8_t> parsed;
            if (!(command >> off >> byte) || !parseOffset(off, pos) || pos >= data.size() ||
                !parseHex(byte, parsed) || parsed.size() != 1) {
                std::cout << "Usage: edit <existing offset> <single hex byte>\n"; continue;
            }
            undo.emplace_back(pos, data[pos]);
            data[pos] = parsed[0];
            std::cout << "Updated offset 0x" << std::hex << pos << std::dec << ".\n";
        } else if (op == "undo") {
            if (undo.empty()) { std::cout << "Nothing to undo.\n"; continue; }
            data[undo.back().first] = undo.back().second;
            std::cout << "Restored offset 0x" << std::hex << undo.back().first << std::dec << ".\n";
            undo.pop_back();
        } else if (op == "search") {
            std::string rest;
            std::getline(command, rest);
            std::vector<std::uint8_t> needle;
            if (!parseHex(rest, needle)) { std::cout << "Provide one or more hexadecimal bytes.\n"; continue; }
            auto found = std::search(data.begin(), data.end(), needle.begin(), needle.end());
            if (found == data.end()) std::cout << "Not found.\n";
            else {
                cursor = static_cast<std::size_t>(found - data.begin());
                std::cout << "Found at offset 0x" << std::hex << cursor << std::dec << ".\n";
            }
        } else if (op == "save-as") {
            std::string destination;
            std::getline(command >> std::ws, destination);
            if (destination.empty()) { std::cout << "Usage: save-as <path>\n"; continue; }
            std::error_code statusError;
            const bool destinationExists = std::filesystem::exists(destination, statusError);
            if (statusError) {
                std::cout << "Cannot inspect destination: " << statusError.message() << '\n';
                continue;
            }
            if (destinationExists) {
                std::cout << "Destination exists. Type OVERWRITE to replace it: ";
                std::string answer;
                if (!std::getline(std::cin, answer) || answer != "OVERWRITE") {
                    std::cout << "Save cancelled.\n"; continue;
                }
            }
            std::ofstream output(destination, std::ios::binary | std::ios::trunc);
            if (!output) { std::cout << "Cannot create destination.\n"; continue; }
            if (!data.empty())
                output.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
            output.close();
            if (!output) std::cout << "Write failed; destination may be incomplete.\n";
            else std::cout << "Saved " << data.size() << " bytes to " << destination << ".\n";
        } else std::cout << "Unknown command. Type 'help'.\n";
    }
    return 0;
}
