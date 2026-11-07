#ifndef DATABASE_HELPER_HPP
#define DATABASE_HELPER_HPP

#include <fstream>
#include <string>
#include <cstdio>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
// Windows defines ERROR as a macro, conflicting with the reader's existing API.
#undef ERROR
#endif

// Reads one pipe-separated row at a time; modules own and validate their records.
class DatabaseReader {
public:
    enum Result { ROW, END, ERROR };

    void close() { file.close(); ready = false; }

    bool open(const std::string& path, const std::string& expectedHeader,
              std::string& error) {
        file.close();
        file.clear();
        ready = false;
        lineNumber = 0;
        error.clear();
        file.open(path.c_str());
        if (!file) {
            error = "Cannot open database file: " + path;
            return false;
        }
        std::string header;
        if (!std::getline(file, header)) {
            error = "Missing database header: " + path;
            return false;
        }
        lineNumber = 1;
        stripCR(header);
        if (header != expectedHeader) {
            error = "Unexpected database header: " + path;
            return false;
        }
        columnCount = 1;
        for (char ch : header)
            if (ch == '|') ++columnCount;
        ready = true;
        return true;
    }

    template <std::size_t N>
    Result readRow(std::string (&fields)[N], std::string& error) {
        error.clear();
        for (std::size_t i = 0; i < N; ++i) fields[i].clear();
        if (!ready) {
            error = "Open a valid database file before reading.";
            return ERROR;
        }
        if (N != columnCount) {
            error = "Field array size does not match the database header.";
            return ERROR;
        }
        std::string line;
        if (!std::getline(file, line)) {
            if (file.eof() && !file.bad()) return END;
            ready = false;
            error = "Database read failed after line " + std::to_string(lineNumber) + ".";
            return ERROR;
        }
        ++lineNumber;
        stripCR(line);
        std::size_t count = 1;
        for (char ch : line)
            if (ch == '|') ++count;
        if (count != N || line.find('\r') != std::string::npos) {
            ready = false;
            error = "Invalid database row at line " + std::to_string(lineNumber) + ".";
            return ERROR;
        }
        std::size_t start = 0;
        for (std::size_t i = 0; i < N; ++i) {
            const std::size_t end = line.find('|', start);
            fields[i] = line.substr(start, end == std::string::npos ? end : end - start);
            if (end != std::string::npos) start = end + 1;
        }
        return ROW;
    }

private:
    std::ifstream file;
    bool ready = false;
    std::size_t columnCount = 0;
    unsigned long lineNumber = 0;

    static void stripCR(std::string& line) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
    }
};

class DatabaseHelper {
public:
    static bool replaceFile(const std::string& temporary, const std::string& path) {
#ifdef _WIN32
        return MoveFileExA(temporary.c_str(), path.c_str(),
                          MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        return std::rename(temporary.c_str(), path.c_str()) == 0;
#endif
    }
    // The first column is the immutable record ID in all four tables.
    template <std::size_t N>
    static bool editRow(const std::string& path, const std::string& header,
                        const std::string& id, const std::string (&fields)[N],
                        std::string& error) {
        return rewrite<N>(path, header, id, fields, error);
    }

    template <std::size_t N>
    static bool deleteRow(const std::string& path, const std::string& header,
                          const std::string& id, std::string& error) {
        return rewrite<N>(path, header, id, nullptr, error);
    }

private:
    template <std::size_t N>
    static bool rewrite(const std::string& path, const std::string& header,
                        const std::string& id, const std::string* replacement,
                        std::string& error) {
        error.clear();
        if (id.empty() || id.find_first_of("|\r\n") != std::string::npos) {
            error = "Invalid record ID.";
            return false;
        }
        if (replacement) {
            if (replacement[0] != id) {
                error = "Editing the record ID is not allowed.";
                return false;
            }
            for (std::size_t i = 0; i < N; ++i) {
                if (replacement[i].find_first_of("|\r\n") != std::string::npos) {
                    error = "Fields cannot contain pipes or newlines.";
                    return false;
                }
            }
        }
        DatabaseReader reader;
        if (!reader.open(path, header, error)) return false;
        // shortcut: single running application only; add file locking for concurrent writers.
        const std::string temporary = path + ".tmp";
        {
            std::ifstream existing(temporary.c_str());
            if (existing.good()) {
                error = "Temporary file already exists; inspect it before retrying: " + temporary;
                return false;
            }
        }
        std::ofstream output(temporary.c_str(), std::ios::binary);
        if (!output) {
            error = "Cannot create temporary file: " + temporary;
            return false;
        }
        output << header << '\n';
        std::string fields[N];
        unsigned matches = 0;
        DatabaseReader::Result result;
        while ((result = reader.readRow(fields, error)) == DatabaseReader::ROW) {
            const std::string* row = fields;
            if (fields[0] == id) {
                ++matches;
                if (!replacement) continue;
                row = replacement;
            }
            for (std::size_t i = 0; i < N; ++i) {
                if (i) output << '|';
                output << row[i];
            }
            output << '\n';
        }
        reader.close();
        output.close();
        if (result == DatabaseReader::ERROR || !output || matches != 1) {
            if (result != DatabaseReader::ERROR) {
                if (!output) error = "Failed to write database changes.";
                else error = matches == 0 ? "Record ID not found: " + id
                                         : "Duplicate record ID: " + id;
            }
            if (std::remove(temporary.c_str()) != 0)
                error += " Could not remove temporary file: " + temporary;
            return false;
        }
        const bool replaced = replaceFile(temporary, path);
        if (!replaced) {
            error = "Could not replace database; original preserved. Changes remain in " + temporary;
            return false;
        }
        return true;
    }
};

#endif
