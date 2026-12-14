
#include <iostream>
#include <fstream>
#include <vector>
#include <unordered_map>
#include <string>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <stdexcept>
#include <algorithm>

using namespace std;

// =====================================================
// OBSLUGA BITOW
// =====================================================

class BitWriter {
public:
    vector<uint8_t> data;
    uint64_t count = 0;

    void writeBit(int bit) {
        if (count % 8 == 0)
            data.push_back(0);

        if (bit)
            data.back() |= (1 << (7 - count % 8));

        count++;
    }

    void writeBits(uint64_t value, int length) {
        for (int i = length - 1; i >= 0; i--)
            writeBit((value >> i) & 1);
    }
};

class BitReader {
    const vector<uint8_t>& data;
    uint64_t count;
    uint64_t pos = 0;

public:
    BitReader(const vector<uint8_t>& d, uint64_t bits)
        : data(d), count(bits) {}

    int readBit() {
        if (pos >= count)
            throw runtime_error("Nieoczekiwany koniec strumienia bitow.");

        int bit = (data[pos / 8] >> (7 - pos % 8)) & 1;
        pos++;
        return bit;
    }

    uint64_t getPosition() const {
        return pos;
    }

    uint64_t remaining() const {
        return count - pos;
    }
};

// =====================================================
// FUNKCJE POMOCNICZE
// =====================================================

vector<int> binary(uint64_t n) {
    vector<int> result;

    while (n > 0) {
        result.push_back(n & 1);
        n >>= 1;
    }

    reverse(result.begin(), result.end());
    return result;
}

int bitLength(uint64_t n) {
    int length = 0;

    while (n) {
        length++;
        n >>= 1;
    }

    return length;
}

// =====================================================
// ELIAS GAMMA
// =====================================================

void encodeGamma(BitWriter& out, uint64_t n) {
    if (n == 0)
        throw runtime_error("Gamma: liczba musi byc dodatnia.");

    int len = bitLength(n);

    for (int i = 0; i < len - 1; i++)
        out.writeBit(0);

    out.writeBits(n, len);
}

uint64_t decodeGamma(BitReader& in) {
    int len = 1;

    while (in.readBit() == 0) {
        len++;

        if (len > 63)
            throw runtime_error("Niepoprawny kod gamma.");
    }

    uint64_t n = 1;

    for (int i = 1; i < len; i++)
        n = (n << 1) | in.readBit();

    return n;
}

// =====================================================
// ELIAS DELTA
// =====================================================

void encodeDelta(BitWriter& out, uint64_t n) {
    if (n == 0)
        throw runtime_error("Delta: liczba musi byc dodatnia.");

    int len = bitLength(n);

    // Dlugosc liczby kodujemy kodem gamma
    encodeGamma(out, len);

    // Zapisujemy bity liczby bez pierwszej jedynki
    if (len > 1) {
        uint64_t mask = (1ULL << (len - 1)) - 1;
        out.writeBits(n & mask, len - 1);
    }
}

uint64_t decodeDelta(BitReader& in) {
    int len = (int)decodeGamma(in);

    if (len < 1 || len > 63)
        throw runtime_error("Niepoprawny kod delta.");

    uint64_t n = 1;

    for (int i = 1; i < len; i++)
        n = (n << 1) | in.readBit();

    return n;
}

// =====================================================
// ELIAS OMEGA
// =====================================================


void encodeOmega(BitWriter& out, uint64_t n) {
    if (n == 0)
        throw runtime_error("Omega: liczba musi byc dodatnia.");

    vector<vector<int>> parts;

    while (n > 1) {
        parts.push_back(binary(n));
        n = bitLength(n) - 1;
    }

    // Bloki zapisujemy w odwrotnej kolejnosci
    for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        for (int bit : *it)
            out.writeBit(bit);
    }

    // Bit konczacy kod omega
    out.writeBit(0);
}

uint64_t decodeOmega(BitReader& in) {
    uint64_t n = 1;

    while (in.readBit() == 1) {
        if (n > 63)
            throw runtime_error("Niepoprawny kod omega.");

        int len = (int)n;
        n = 1;

        for (int i = 0; i < len; i++)
            n = (n << 1) | in.readBit();
    }

    return n;
}


// =====================================================
// KODOWANIE FIBONACCIEGO
// =====================================================

void encodeFibonacci(BitWriter& out, uint64_t n) {
    if (n == 0)
        throw runtime_error("Fibonacci: liczba musi byc dodatnia.");

    vector<uint64_t> fib = {1, 2};

    while (fib.back() <= n) {
        uint64_t a = fib[fib.size() - 2];
        uint64_t b = fib.back();

        if (UINT64_MAX - a < b)
            break;

        fib.push_back(a + b);
    }

    vector<int> bits(fib.size(), 0);

    for (int i = (int)fib.size() - 1; i >= 0; i--) {
        if (fib[i] <= n) {
            bits[i] = 1;
            n -= fib[i];
        }
    }

    while (!bits.empty() && bits.back() == 0)
        bits.pop_back();

    for (int b : bits)
        out.writeBit(b);

    // Bit terminujacy
    out.writeBit(1);
}

uint64_t decodeFibonacci(BitReader& in) {
    uint64_t a = 1;
    uint64_t b = 2;
    uint64_t result = 0;

    int previous = 0;

    while (true) {
        int bit = in.readBit();

        // Dwa kolejne bity 1 oznaczaja koniec liczby
        if (previous == 1 && bit == 1)
            return result;

        if (bit) {
            if (UINT64_MAX - result < a)
                throw runtime_error("Przepelnienie kodu Fibonacci.");

            result += a;
        }

        previous = bit;

        uint64_t next = a + b;

        if (next < b)
            throw runtime_error("Przepelnienie ciagu Fibonacci.");

        a = b;
        b = next;
    }
}

// =====================================================
// WYBOR KODOWANIA UNIWERSALNEGO
// =====================================================

// 0 - Elias omega
// 1 - Elias gamma
// 2 - Elias delta
// 3 - Fibonacci

void encodeNumber(BitWriter& out, uint64_t n, int method) {
    switch (method) {
        case 0: encodeOmega(out, n); break;
        case 1: encodeGamma(out, n); break;
        case 2: encodeDelta(out, n); break;
        case 3: encodeFibonacci(out, n); break;
        default: throw runtime_error("Nieznana metoda kodowania.");
    }
}

uint64_t decodeNumber(BitReader& in, int method) {
    switch (method) {
        case 0: return decodeOmega(in);
        case 1: return decodeGamma(in);
        case 2: return decodeDelta(in);
        case 3: return decodeFibonacci(in);
        default: throw runtime_error("Nieznana metoda kodowania.");
    }
}

// =====================================================
// ALGORYTM LZW - KODOWANIE
// =====================================================

vector<uint32_t> LZWEncode(const vector<uint8_t>& input) {
    unordered_map<uint64_t, uint32_t> dict;

    for (int i = 0; i < 256; i++)
        dict[i] = i;

    uint32_t nextCode = 256;

    vector<uint32_t> output;

    if (input.empty())
        return output;

    uint32_t w = input[0];

    for (size_t i = 1; i < input.size(); i++) {
        uint8_t c = input[i];

        uint64_t key = ((uint64_t)w << 8) | c;

        auto it = dict.find(key);

        if (it != dict.end()) {
            w = it->second;
        }
        else {
            output.push_back(w);

            if (nextCode == UINT32_MAX)
                throw runtime_error("Przekroczono limit slownika LZW.");

            dict[key] = nextCode++;
            w = c;
        }
    }

    output.push_back(w);

    return output;
}

// =====================================================
// ALGORYTM LZW - DEKODOWANIE
// =====================================================

vector<uint8_t> LZWDecode(const vector<uint32_t>& codes) {
    vector<vector<uint8_t>> dict(256);

    for (int i = 0; i < 256; i++)
        dict[i] = {(uint8_t)i};

    vector<uint8_t> output;

    if (codes.empty())
        return output;

    if (codes[0] >= 256)
        throw runtime_error("Niepoprawny pierwszy kod LZW.");

    vector<uint8_t> previous = dict[codes[0]];

    output.insert(output.end(),
                  previous.begin(), previous.end());

    for (size_t i = 1; i < codes.size(); i++) {
        uint32_t code = codes[i];

        vector<uint8_t> current;

        if (code < dict.size()) {
            current = dict[code];
        }
        else if (code == dict.size()) {
            current = previous;
            current.push_back(previous[0]);
        }
        else {
            throw runtime_error("Niepoprawny indeks slownika LZW.");
        }

        output.insert(output.end(),
                      current.begin(), current.end());

        vector<uint8_t> newEntry = previous;
        newEntry.push_back(current[0]);

        dict.push_back(newEntry);

        previous = current;
    }

    return output;
}

// =====================================================
// ENTROPIA SHANNONA
// =====================================================

double calculateEntropy(const vector<uint8_t>& data) {
    if (data.empty())
        return 0.0;

    uint64_t frequency[256] = {};

    for (uint8_t c : data)
        frequency[c]++;

    double entropy = 0.0;
    double size = (double)data.size();

    for (int i = 0; i < 256; i++) {
        if (frequency[i] > 0) {
            double p = frequency[i] / size;
            entropy -= p * log2(p);
        }
    }

    return entropy;
}

double calculateBitEntropy(const BitWriter& bits) {
    if (bits.count == 0)
        return 0.0;

    uint64_t ones = 0;

    for (uint64_t i = 0; i < bits.count; i++) {
        if ((bits.data[i / 8] >> (7 - i % 8)) & 1)
            ones++;
    }

    double p = (double)ones / bits.count;

    if (p == 0.0 || p == 1.0)
        return 0.0;

    return -p * log2(p) - (1 - p) * log2(1 - p);
}

// =====================================================
// OBSLUGA NAGLOWKA PLIKU
// =====================================================

void writeHeader(ofstream& file,
                 int method,
                 uint64_t originalSize,
                 uint64_t bitCount) {

    // Magic number: LZWU
    file.write("LZWU", 4);

    uint8_t version = 1;
    file.write((char*)&version, 1);

    uint8_t m = method;
    file.write((char*)&m, 1);

    auto write64 = [&](uint64_t value) {
        for (int i = 0; i < 8; i++) {
            uint8_t b = (value >> (i * 8)) & 255;
            file.write((char*)&b, 1);
        }
    };

    write64(originalSize);
    write64(bitCount);
}

uint64_t read64(ifstream& file) {
    uint64_t value = 0;

    for (int i = 0; i < 8; i++) {
        uint8_t b;

        if (!file.read((char*)&b, 1))
            throw runtime_error("Niekompletny naglowek.");

        value |= (uint64_t)b << (i * 8);
    }

    return value;
}

// =====================================================
// KODOWANIE PLIKU
// =====================================================

void compressFile(const string& inputName,
                  const string& outputName,
                  int method) {

    ifstream input(inputName, ios::binary);

    if (!input)
        throw runtime_error("Nie mozna otworzyc pliku wejsciowego.");

    vector<uint8_t> data(
        (istreambuf_iterator<char>(input)),
        istreambuf_iterator<char>()
    );

    input.close();

    // Entropia pliku oryginalnego
    double inputEntropy = calculateEntropy(data);

    // LZW
    vector<uint32_t> codes = LZWEncode(data);

    // Kodowanie uniwersalne
    BitWriter bits;

    for (uint32_t code : codes)
        encodeNumber(bits, (uint64_t)code + 1, method);

    // Zapis pliku
    ofstream output(outputName, ios::binary);

    if (!output)
        throw runtime_error("Nie mozna utworzyc pliku wynikowego.");

    writeHeader(output, method, data.size(), bits.count);

    if (!bits.data.empty()) {
        output.write((char*)bits.data.data(), bits.data.size());
    }

    output.close();

    uint64_t outputSize = 22 + bits.data.size();

    // Statystyki
    double originalBits = (double)data.size() * 8;
    double compressedBits = (double)outputSize * 8;

    double ratio = 0.0;
    double degree = 0.0;

    if (originalBits > 0) {
        ratio = originalBits / compressedBits;
        degree = (1.0 - compressedBits / originalBits) * 100.0;
    }

    double codeEntropy = calculateBitEntropy(bits);

    cout << "\n========== WYNIKI KOMPRESJI ==========\n";

    cout << "Plik wejsciowy: " << inputName << "\n";
    cout << "Plik wynikowy:  " << outputName << "\n";

    cout << "\nMetoda kodowania: ";

    const string names[] = {
        "Elias omega",
        "Elias gamma",
        "Elias delta",
        "Fibonacci"
    };

    cout << names[method] << "\n";

    cout << "\nLiczba symboli LZW: " << codes.size() << "\n";

    cout << "Dlugosc pliku wejsciowego: "
         << data.size() << " bajtow ("
         << originalBits << " bitow)\n";

    cout << "Dlugosc kodu: "
         << compressedBits << " bitow ("
         << outputSize << " bajtow, z naglowkiem)\n";

    cout << "Dlugosc samego strumienia kodowego: "
         << bits.count << " bitow\n";

    cout << fixed << setprecision(4);

    cout << "Stopien kompresji (wejscie/wyjscie): "
         << ratio << "\n";

    cout << "Redukcja rozmiaru: "
         << degree << "%\n";

    cout << "Entropia pliku wejsciowego: "
         << inputEntropy << " bit/symbol\n";

    cout << "Entropia strumienia kodowego: "
         << codeEntropy << " bit/bit\n";

    cout << "======================================\n";
}

// =====================================================
// DEKODOWANIE PLIKU
// =====================================================

void decompressFile(const string& inputName,
                    const string& outputName) {

    ifstream input(inputName, ios::binary);

    if (!input)
        throw runtime_error("Nie mozna otworzyc pliku zakodowanego.");

    char magic[4];

    if (!input.read(magic, 4) ||
        string(magic, 4) != "LZWU") {
        throw runtime_error("Niepoprawny format pliku.");
    }

    uint8_t version, method;

    if (!input.read((char*)&version, 1) ||
        !input.read((char*)&method, 1)) {
        throw runtime_error("Niekompletny naglowek.");
    }

    if (version != 1)
        throw runtime_error("Nieobslugiwana wersja formatu.");

    if (method > 3)
        throw runtime_error("Nieznana metoda kodowania.");

    uint64_t originalSize = read64(input);
    uint64_t bitCount = read64(input);

    uint64_t byteCount = (bitCount + 7) / 8;

    if (byteCount > SIZE_MAX)
        throw runtime_error("Plik jest zbyt duzy.");

    vector<uint8_t> payload((size_t)byteCount);

    if (!payload.empty() &&
        !input.read((char*)payload.data(), payload.size())) {
        throw runtime_error("Niekompletne dane zakodowane.");
    }

    input.close();

    BitReader bits(payload, bitCount);

    vector<uint32_t> codes;

    while (bits.remaining() > 0) {
        uint64_t value = decodeNumber(bits, method);

        if (value == 0 || value > UINT32_MAX)
            throw runtime_error("Niepoprawny indeks LZW.");

        codes.push_back((uint32_t)(value - 1));
    }

    vector<uint8_t> result = LZWDecode(codes);

    // if (result.size() != originalSize)
    //     throw runtime_error("Nieprawidlowa dlugosc odtworzonego pliku.");

    ofstream output(outputName, ios::binary);

    if (!output)
        throw runtime_error("Nie mozna utworzyc pliku wyjsciowego.");

    if (!result.empty()) {
        output.write((char*)result.data(), result.size());
    }

    output.close();

    cout << "\n========== DEKODOWANIE ==========\n";
    cout << "Metoda kodowania: " << method << "\n";
    cout << "Liczba odtworzonych bajtow: "
         << result.size() << "\n";
    cout << "Plik wynikowy: " << outputName << "\n";
    cout << "Dekodowanie zakonczone poprawnie.\n";
    cout << "================================\n";
}

// =====================================================
// FUNKCJA MAIN
// =====================================================

int main(int argc, char* argv[]) {
    try {
        if (argc < 4) {
            cout << "Uzycie:\n\n";

            cout << "Kodowanie:\n";
            cout << "lzw -e plik_we plik_wy [omega|gamma|delta|fib]\n\n";

            cout << "Dekodowanie:\n";
            cout << "lzw -d plik_we plik_wy\n\n";

            cout << "Domyslna metoda: omega\n";

            return 0;
        }

        string operation = argv[1];
        string inputName = argv[2];
        string outputName = argv[3];

        if (operation == "-e") {
            int method = 0;

            if (argc >= 5) {
                string m = argv[4];

                if (m == "omega") method = 0;
                else if (m == "gamma") method = 1;
                else if (m == "delta") method = 2;
                else if (m == "fib") method = 3;
                else throw runtime_error("Nieznana metoda kodowania.");
            }

            compressFile(inputName, outputName, method);
        }
        else if (operation == "-d") {
            decompressFile(inputName, outputName);
        }
        else {
            throw runtime_error("Nieznana operacja. Uzyj -c lub -d.");
        }
    }
    catch (const exception& e) {
        cerr << "\nBLAD: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
