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

using namespace std;

class DatabaseReader {
public:
    enum Result { ROW, END, ERROR };

    // Close the database reader.
    void close() {
        file.close();
        ready = false;
    }

    // Open a database file and check its header.
    bool open(const string& path, const string& expectedHeader, string& error) {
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
        string header;
        if (!getline(file, header)) {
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
            if (ch == '|')
                ++columnCount;
        ready = true;
        return true;
    }

    // Read and validate one database row.
    template <size_t N>
    Result readRow(string (&fields)[N], string& error) {
        error.clear();
        for (size_t i = 0; i < N; ++i)
            fields[i].clear();
        if (!ready) {
            error = "Open a valid database file before reading.";
            return ERROR;
        }
        if (N != columnCount) {
            error = "Field array size does not match the database header.";
            return ERROR;
        }
        string line;
        if (!getline(file, line)) {
            if (file.eof() && !file.bad())
                return END;
            ready = false;
            error = "Database read failed after line " + to_string(lineNumber) + ".";
            return ERROR;
        }
        ++lineNumber;
        stripCR(line);
        size_t count = 1;
        for (char ch : line)
            if (ch == '|')
                ++count;
        if (count != N || line.find('\r') != string::npos) {
            ready = false;
            error = "Invalid database row at line " + to_string(lineNumber) + ".";
            return ERROR;
        }
        size_t start = 0;
        for (size_t i = 0; i < N; ++i) {
            const size_t end = line.find('|', start);
            fields[i] = line.substr(start, end == string::npos ? end : end - start);
            if (end != string::npos)
                start = end + 1;
        }
        return ROW;
    }

private:
    ifstream file;
    bool ready = false;
    size_t columnCount = 0;
    unsigned long lineNumber = 0;

    // Remove a Windows line ending.
    static void stripCR(string& line) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
    }
};

class DatabaseHelper {
public:
    // Replace a saved file with its prepared version.
    static bool replaceFile(const string& temporary, const string& path) {
#ifdef _WIN32
        return MoveFileExA(temporary.c_str(), path.c_str(),
                           MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
        return rename(temporary.c_str(), path.c_str()) == 0;
#endif
    }

    // Update a database row by ID.
    template <size_t N>
    static bool editRow(const string& path, const string& header, const string& id,
                        const string (&fields)[N], string& error) {
        return rewrite<N>(path, header, id, fields, error);
    }

    // Remove a database row by ID.
    template <size_t N>
    static bool deleteRow(const string& path, const string& header, const string& id,
                          string& error) {
        return rewrite<N>(path, header, id, nullptr, error);
    }

private:
    // Write a changed table before replacing the original.
    template <size_t N>
    static bool rewrite(const string& path, const string& header, const string& id,
                        const string* replacement, string& error) {
        error.clear();
        if (id.empty() || id.find_first_of("|\r\n") != string::npos) {
            error = "Invalid record ID.";
            return false;
        }
        if (replacement) {
            if (replacement[0] != id) {
                error = "Editing the record ID is not allowed.";
                return false;
            }
            for (size_t i = 0; i < N; ++i) {
                if (replacement[i].find_first_of("|\r\n") != string::npos) {
                    error = "Fields cannot contain pipes or newlines.";
                    return false;
                }
            }
        }
        DatabaseReader reader;
        if (!reader.open(path, header, error))
            return false;
        // shortcut: single running application only; add file locking for concurrent writers.
        const string temporary = path + ".tmp";
        {
            ifstream existing(temporary.c_str());
            if (existing.good()) {
                error = "Temporary file already exists; inspect it before retrying: " + temporary;
                return false;
            }
        }
        ofstream output(temporary.c_str(), ios::binary);
        if (!output) {
            error = "Cannot create temporary file: " + temporary;
            return false;
        }
        output << header << '\n';
        string fields[N];
        unsigned matches = 0;
        DatabaseReader::Result result;
        while ((result = reader.readRow(fields, error)) == DatabaseReader::ROW) {
            const string* row = fields;
            if (fields[0] == id) {
                ++matches;
                if (!replacement)
                    continue;
                row = replacement;
            }
            for (size_t i = 0; i < N; ++i) {
                if (i)
                    output << '|';
                output << row[i];
            }
            output << '\n';
        }
        reader.close();
        output.close();
        if (result == DatabaseReader::ERROR || !output || matches != 1) {
            if (result != DatabaseReader::ERROR) {
                if (!output)
                    error = "Failed to write database changes.";
                else
                    error =
                        matches == 0 ? "Record ID not found: " + id : "Duplicate record ID: " + id;
            }
            if (remove(temporary.c_str()) != 0)
                error += " Could not remove temporary file: " + temporary;
            return false;
        }
        const bool replaced = replaceFile(temporary, path);
        if (!replaced) {
            error =
                "Could not replace database; original preserved. Changes remain in " + temporary;
            return false;
        }
        return true;
    }
};

#endif
