// Catalog of built-in and user data (data/builtin/*.json, format evs-catalog/1).
// Loader contract: docs/data_digest.md, section 1. Numbers are converted to SI on load;
// 'unit' and 'raw' keep the book's form for display.
#pragma once

#include "pd/json.h"

#include <map>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace pd {

class CatalogError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

enum class Status { Verified, Checked, Transcribed, Conflict, Derived };

Status parseStatus(const std::string& s);
const char* statusKey(Status s);

// Citation of a book page (PDF sheet) or a web source (locator).
struct SourceRef {
    std::string book;
    std::vector<int> sheets;
    std::string locator;
    std::string table;
    std::string article;
    std::string formula;
    std::string kind;

    // Short form for the solution trace: "vzd2019, л. 241, табл. 3.1".
    std::string text() const;
};

// A value from a book: single value, range, bound or value with tolerance, or a text.
struct Quantity {
    bool numeric = false;
    bool hasV = false, hasMin = false, hasMax = false, hasTol = false;
    double v = 0, min = 0, max = 0, tol = 0;  // SI
    double siFactor = 1;                       // SI value = book value * siFactor
    std::string unit;                          // book unit
    std::string raw;                           // as printed
    std::string text;                          // non-numeric value

    // Throw CatalogError if the needed part is missing.
    double value() const;  // v
    double upper() const;  // max, else v (+tol)
    double lower() const;  // min, else v (-tol)
    double inBookUnits(double si) const { return si / siFactor; }
};

double siFactorOf(const std::string& unit);  // throws CatalogError for an unknown unit

// A quantity object from JSON ({v|min|max|tol, unit, raw} or {text}). Throws CatalogError.
Quantity quantityFromJson(const json::Value& j, const std::string& where);

struct Record {
    std::string id;
    std::string name;
    std::string kind;
    std::vector<std::string> aliases;
    Status status = Status::Transcribed;
    std::vector<SourceRef> sources;
    std::vector<std::string> notes;
    std::map<std::string, Quantity> params;
    json::Value json;  // the whole item, for fields without a typed accessor
    std::string file;  // catalog file name
    bool user = false; // from the user layer

    const Quantity* param(const std::string& key) const;
    const Quantity& requireParam(const std::string& key) const;  // throws CatalogError
    std::string paramText(const std::string& key) const;          // "" when absent
};

using Detonator = Record;
using MethodRule = Record;
using Book = Record;

enum class WireBasis {
    Core,  // r_per_km is the resistance of one core (СП-1, СП-2, cables)
    Wire   // r_per_km is the resistance of the whole wire (СПП-1; СПП-2 = loop of both cores)
};

struct Wire : Record {
    int cores = 1;
    WireBasis basis = WireBasis::Core;
    double ohmPerMeter() const;  // r_per_km in SI
    // Resistance of one conductor per metre: r_per_km, or half of it for a loop value (СПП-2).
    double conductorOhmPerMeter() const;
};

struct MachineLimit {
    std::string scheme;  // series | parallel | pairs
    std::string ed;      // detonator id
    Quantity maxCount;
    Quantity maxR;
    SourceRef source;
};

struct CurrentSource : Record {
    std::string set;  // rpr69 | vzd2019 | web
    std::vector<MachineLimit> limits;
    bool isMachine() const { return kind == "capacitor_machine" || kind == "magnetoelectric_machine"; }
};

template <class T>
class Table {
public:
    const T* find(const std::string& id) const {
        auto it = index_.find(id);
        return it == index_.end() ? nullptr : &rows_[it->second];
    }
    const std::vector<T>& all() const { return rows_; }
    bool add(T row) {
        if (index_.count(row.id)) return false;
        index_[row.id] = rows_.size();
        rows_.push_back(std::move(row));
        return true;
    }

private:
    std::vector<T> rows_;
    std::unordered_map<std::string, std::size_t> index_;
};

class Catalog {
public:
    // Adds one catalog file. 'name' is used in error messages. Ids must be unique per category,
    // including between the built-in and the user layer. Throws CatalogError.
    void addFile(const std::string& name, const std::string& text, bool user = false);

    // Reads the built-in files from a directory (std::ifstream). For tests and tools; the Qt app
    // reads files with QFile (non-ASCII paths on Windows) and calls addFile().
    static Catalog loadBuiltinDirectory(const std::string& dir);
    static const std::vector<std::string>& builtinFiles();

    const Table<Book>& books() const { return books_; }
    const Table<Detonator>& detonators() const { return detonators_; }
    const Table<Wire>& wires() const { return wires_; }
    const Table<CurrentSource>& sources() const { return sources_; }
    const Table<MethodRule>& method() const { return method_; }
    const Table<Record>& structures() const { return structures_; }
    const Table<Record>& soils() const { return soils_; }  // tab 3, grunty.json
    const Table<Record>& charges() const { return charges_; }

    const MethodRule& rule(const std::string& id) const;  // throws CatalogError
    // Numeric parameter of a method rule, SI.
    double ruleValue(const std::string& rule, const std::string& param) const;

private:
    Table<Book> books_;
    Table<Detonator> detonators_;
    Table<Wire> wires_;
    Table<CurrentSource> sources_;
    Table<MethodRule> method_;
    Table<Record> structures_;
    Table<Record> soils_;
    Table<Record> charges_;
};

}  // namespace pd
