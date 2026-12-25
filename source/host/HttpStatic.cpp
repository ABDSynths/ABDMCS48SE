// HttpStatic.cpp - Servido de ficheros estaticos del host de diagnostico.
//
// Parte de HttpServer. Duplica el mapeo extension -> MIME porque el resto
// del servidor no lo necesita: solo serveStatic responde con ficheros.

#include "host/HttpServer.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace bdmcs48::host {
namespace {

namespace fs = std::filesystem;

std::string contentTypeFor(const fs::path& path)
{
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension == ".html" || extension == ".htm") return "text/html; charset=utf-8";
    if (extension == ".js") return "text/javascript; charset=utf-8";
    if (extension == ".css") return "text/css; charset=utf-8";
    if (extension == ".json") return "application/json; charset=utf-8";
    if (extension == ".svg") return "image/svg+xml";
    return "application/octet-stream";
}

} // namespace

bool HttpServer::serveStatic(const HttpRequest& request, HttpResponse& response) const {
    if (request.method != "GET") {
        response.status = 405;
        response.contentType = "text/plain; charset=utf-8";
        response.body = "solo se admite GET\n";
        return true;
    }
    if (staticRoot_.empty()) {
        response.status = 404;
        response.contentType = "text/plain; charset=utf-8";
        response.body = "no hay directorio estatico configurado\n";
        return true;
    }

    std::string relative = request.path;
    if (relative.empty() || relative == "/") {
        relative = "/index.html";
    }
    // Seguridad: la ruta no puede salirse del directorio servido.
    if (relative.find("..") != std::string::npos) {
        response.status = 404;
        response.contentType = "text/plain; charset=utf-8";
        response.body = "ruta no valida\n";
        return true;
    }

    std::error_code code;
    const fs::path root = fs::weakly_canonical(fs::path(staticRoot_), code);
    if (code) {
        response.status = 404;
        response.body = "no se pudo resolver el directorio estatico\n";
        return true;
    }
    const fs::path target = fs::weakly_canonical(root / fs::path(relative).relative_path(), code);
    if (code || !fs::is_regular_file(target, code) || code) {
        response.status = 404;
        response.contentType = "text/plain; charset=utf-8";
        response.body = "no encontrado\n";
        return true;
    }
    const fs::path relativeTarget = target.lexically_relative(root);
    for (const auto& part : relativeTarget) {
        if (part == "..") {
            return true;
        }
    }


    std::ifstream stream(target, std::ios::binary);
    if (!stream) {
        response.status = 404;
        response.body = "no se pudo abrir el fichero\n";
        return true;
    }
    response.body.assign((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    response.status = 200;
    response.contentType = contentTypeFor(target);
    return true;
}


} // namespace bdmcs48::host
