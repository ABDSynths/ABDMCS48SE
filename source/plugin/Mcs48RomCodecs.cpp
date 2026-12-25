// Mcs48RomCodecs.cpp - Decodificadores de la ROM que llega de la WebUI.
//
// Dos formatos, un solo destino: bytes de programa de 1024, 2048 o 4096.
//   * base64: lo que produce File.arrayBuffer() en la pagina.
//   * Intel HEX: texto con ':'; se aceptan registros 00 (datos) y 01 (fin).
//     Los registros 02/04 se ignoran porque una ROM MCS-48 no pasa de 4 KiB.
//
// Ni el decodificador ni los helpers tocan disco: solo transforman texto.

#include "plugin/Mcs48RomImport.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>

namespace bdmcs48::plugin
{
namespace
{

int base64Value(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

int hexNibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int hexByteAt(const std::string& line, std::size_t position)
{
    if (position + 1 >= line.size()) return -1;
    const int high = hexNibble(line[position]);
    const int low = hexNibble(line[position + 1]);
    if (high < 0 || low < 0) return -1;
    return high * 16 + low;
}

std::size_t romSizeFor(std::size_t highestByte)
{
    if (highestByte <= 1024) return 1024;
    if (highestByte <= 2048) return 2048;
    return 4096;
}

} // namespace

bool decodeBase64(std::string_view text, std::vector<std::uint8_t>& out)
{
    out.clear();
    int buffer = 0;
    int bits = 0;
    for (char c : text)
    {
        if (c == '=') break;
        const int value = base64Value(c);
        if (value < 0) continue; // espacios y saltos de linea
        buffer = (buffer << 6) | value;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            out.push_back(static_cast<std::uint8_t>((buffer >> bits) & 0xFF));
        }
    }
    return !out.empty();
}

bool decodeIntelHex(std::string_view text, std::vector<std::uint8_t>& out, std::string& error)
{
    std::vector<std::uint8_t> image(4096, 0);
    std::size_t highest = 0;
    std::size_t cursor = 0;

    while (cursor < text.size())
    {
        const std::size_t end = text.find('\n', cursor);
        std::string line(text.substr(cursor, end == std::string_view::npos ? std::string_view::npos : end - cursor));
        cursor = end == std::string_view::npos ? text.size() : end + 1;

        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
        if (line.empty() || line.front() != ':') continue;
        if (line.size() < 11)
        {
            error = "Linea Intel HEX demasiado corta.";
            return false;
        }

        const int count = hexByteAt(line, 1);
        const int addressHigh = hexByteAt(line, 3);
        const int addressLow = hexByteAt(line, 5);
        const int type = hexByteAt(line, 7);
        if (count < 0 || addressHigh < 0 || addressLow < 0 || type < 0)
        {
            error = "Linea Intel HEX con caracteres invalidos.";
            return false;
        }

        if (type == 1) break;
        if (type != 0) continue;

        const int address = (addressHigh << 8) | addressLow;
        for (int i = 0; i < count; ++i)
        {
            const int value = hexByteAt(line, 9 + static_cast<std::size_t>(i) * 2);
            const std::size_t at = static_cast<std::size_t>(address + i);
            if (value < 0)
            {
                error = "Linea Intel HEX con datos invalidos.";
                return false;
            }
            if (at >= image.size())
            {
                error = "La direccion del Intel HEX pasa de 4 KiB.";
                return false;
            }
            image[at] = static_cast<std::uint8_t>(value);
            highest = std::max(highest, at + 1);
        }
    }

    if (highest == 0)
    {
        error = "El Intel HEX no contiene datos.";
        return false;
    }

    image.resize(romSizeFor(highest));
    out = std::move(image);
    return true;
}

bool decodeRomPayload(std::string_view fileName, std::string_view payload,
                      std::vector<std::uint8_t>& out, std::string& error)
{
    const bool looksHex = payload.find(':') != std::string_view::npos &&
                          payload.substr(0, 64).find('\n') != std::string_view::npos;
    const bool hexName = fileName.size() >= 4 &&
                         (fileName.substr(fileName.size() - 4) == ".hex" ||
                          fileName.substr(fileName.size() - 4) == ".HEX");

    if (hexName || looksHex) return decodeIntelHex(payload, out, error);
    if (!decodeBase64(payload, out))
    {
        error = "La ROM llego vacia o con base64 invalido.";
        return false;
    }
    return true;
}

std::string sanitizeFileName(std::string_view name)
{
    std::string result;
    for (char c : name)
    {
        const auto raw = static_cast<unsigned char>(c);
        if (c == '/' || c == '\\') break; // solo el nombre, sin directorios
        if (std::isalnum(raw) != 0 || c == '.' || c == '_' || c == '-')
            result.push_back(static_cast<char>(std::tolower(raw)));
    }
    if (result.empty() || result.front() == '.') result.insert(result.begin(), 'r');
    return result;
}

std::string sanitizePackageId(std::string_view id)
{
    std::string result;
    for (char c : id)
    {
        const auto raw = static_cast<unsigned char>(c);
        if (std::isalnum(raw) != 0) result.push_back(static_cast<char>(std::tolower(raw)));
        else if (c == '-' || c == '_' || c == ' ' || c == '.') result.push_back('-');
    }
    while (!result.empty() && result.front() == '-') result.erase(result.begin());
    while (!result.empty() && result.back() == '-') result.pop_back();
    return result;
}

std::string escapeJsonText(std::string_view text)
{
    std::string out;
    out.reserve(text.size() + 8);
    for (char c : text)
    {
        if (c == '"' || c == '\\')
        {
            out.push_back('\\');
            out.push_back(c);
        }
        else if (static_cast<unsigned char>(c) < 0x20)
        {
            char buffer[8];
            std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned char>(c));
            out += buffer;
        }
        else
        {
            out.push_back(c);
        }
    }
    return out;
}

} // namespace bdmcs48::plugin
