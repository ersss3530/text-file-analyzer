#include <clocale>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

struct Statistics {
    std::size_t charactersWithWhitespace{};
    std::size_t charactersWithoutWhitespace{};
    std::size_t words{};
    std::size_t lines{};
    std::size_t nonemptyLines{};
};

class TextAnalyzer {
public:
    Statistics analyze(const std::filesystem::path& filePath) const {
        std::ifstream input(filePath, std::ios::binary);
        if (!input) {
            throw std::runtime_error("Could not open the input file for reading.");
        }

        const std::string bytes((std::istreambuf_iterator<char>(input)),
                                std::istreambuf_iterator<char>());
        if (input.bad()) {
            throw std::runtime_error("An error occurred while reading the file.");
        }

        std::vector<std::uint32_t> text = decodeUtf8(bytes);
        normalizeNewlines(text);
        return count(text);
    }

    void saveReport(const Statistics& result,
                    const std::filesystem::path& outputPath) const {
        std::ofstream output(outputPath, std::ios::binary);
        if (!output) {
            throw std::runtime_error("Could not create the report file.");
        }
        output << report(result);
        if (!output) {
            throw std::runtime_error("An error occurred while writing the report.");
        }
    }

    static std::string report(const Statistics& result) {
        std::ostringstream out;
        out << "Text file analysis results\n"
            << "Characters including whitespace: "
            << result.charactersWithWhitespace << '\n'
            << "Characters excluding whitespace: "
            << result.charactersWithoutWhitespace << '\n'
            << "Words: " << result.words << '\n'
            << "Lines: " << result.lines << '\n'
            << "Non-empty lines: " << result.nonemptyLines << '\n';
        return out.str();
    }

private:
    static bool isWhitespace(std::uint32_t cp) {
        if (cp == 0x20 || (cp >= 0x09 && cp <= 0x0D) || cp == 0x85 ||
            cp == 0xA0 || cp == 0x1680 || cp == 0x2028 || cp == 0x2029 ||
            cp == 0x202F || cp == 0x205F || cp == 0x3000) {
            return true;
        }
        return cp >= 0x2000 && cp <= 0x200A;
    }

    static std::vector<std::uint32_t> decodeUtf8(const std::string& bytes) {
        std::vector<std::uint32_t> result;
        std::size_t i = 0;
        if (bytes.size() >= 3 &&
            static_cast<unsigned char>(bytes[0]) == 0xEF &&
            static_cast<unsigned char>(bytes[1]) == 0xBB &&
            static_cast<unsigned char>(bytes[2]) == 0xBF) {
            i = 3; // UTF-8 BOM
        }

        while (i < bytes.size()) {
            const auto first = static_cast<unsigned char>(bytes[i]);
            std::uint32_t cp = 0;
            std::size_t length = 0;
            if (first <= 0x7F) {
                cp = first; length = 1;
            } else if (first >= 0xC2 && first <= 0xDF) {
                cp = first & 0x1F; length = 2;
            } else if (first >= 0xE0 && first <= 0xEF) {
                cp = first & 0x0F; length = 3;
            } else if (first >= 0xF0 && first <= 0xF4) {
                cp = first & 0x07; length = 4;
            } else {
                throw std::runtime_error("The file contains an invalid UTF-8 sequence.");
            }
            if (i + length > bytes.size()) {
                throw std::runtime_error("The file contains an incomplete UTF-8 character.");
            }
            for (std::size_t j = 1; j < length; ++j) {
                const auto next = static_cast<unsigned char>(bytes[i + j]);
                if ((next & 0xC0) != 0x80) {
                    throw std::runtime_error("The file contains an invalid UTF-8 sequence.");
                }
                cp = (cp << 6) | (next & 0x3F);
            }
            if ((length == 2 && cp < 0x80) ||
                (length == 3 && cp < 0x800) ||
                (length == 4 && cp < 0x10000) ||
                (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) {
                throw std::runtime_error("The file contains an invalid UTF-8 character.");
            }
            result.push_back(cp);
            i += length;
        }
        return result;
    }

    static void normalizeNewlines(std::vector<std::uint32_t>& text) {
        std::vector<std::uint32_t> normalized;
        normalized.reserve(text.size());
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '\r') {
                if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
                normalized.push_back('\n');
            } else {
                normalized.push_back(text[i]);
            }
        }
        text.swap(normalized);
    }

    static Statistics count(const std::vector<std::uint32_t>& text) {
        Statistics result;
        result.charactersWithWhitespace = text.size();
        bool insideWord = false;
        bool lineHasContent = false;
        for (const auto cp : text) {
            const bool whitespace = isWhitespace(cp);
            if (!whitespace) ++result.charactersWithoutWhitespace;
            if (!whitespace && !insideWord) ++result.words;
            insideWord = !whitespace;

            if (cp == '\n') {
                ++result.lines;
                if (lineHasContent) ++result.nonemptyLines;
                lineHasContent = false;
            } else if (!whitespace) {
                lineHasContent = true;
            }
        }
        if (!text.empty() && text.back() != '\n') {
            ++result.lines;
            if (lineHasContent) ++result.nonemptyLines;
        }
        return result;
    }
};

static std::filesystem::path pathFromUtf8(const std::string& value) {
    std::string path = value;
    if (path.size() >= 2 && path.front() == '"' && path.back() == '"') {
        path = path.substr(1, path.size() - 2);
    }
    return std::filesystem::u8path(path);
}

int main() {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    std::setlocale(LC_ALL, "");
    TextAnalyzer analyzer;
    std::cout << "Text File Analyzer\n";
    while (true) {
        std::cout << "\n1 - Analyze a file\n2 - Help\n0 - Exit\nChoose an option: ";
        std::string choice;
        if (!std::getline(std::cin, choice)) return 0;
        if (choice == "0") return 0;
        if (choice == "2") {
            std::cout << "Enter the path to a UTF-8 text file. The report can be displayed "
                         "on screen or saved to a separate file.\n";
            continue;
        }
        if (choice != "1") {
            std::cout << "Unknown menu option. Enter 1, 2, or 0.\n";
            continue;
        }

        try {
            std::string source;
            std::cout << "Input file path: ";
            if (!std::getline(std::cin, source) || source.empty()) {
                std::cout << "No file path was entered.\n";
                continue;
            }
            const Statistics result = analyzer.analyze(pathFromUtf8(source));
            std::cout << '\n' << TextAnalyzer::report(result);

            std::string destination;
            std::cout << "Save the report to a file? Enter a path or press Enter to skip: ";
            if (std::getline(std::cin, destination) && !destination.empty()) {
                analyzer.saveReport(result, pathFromUtf8(destination));
                std::cout << "Report saved.\n";
            }
        } catch (const std::exception& error) {
            std::cout << "Error: " << error.what() << '\n';
        }
    }
}
