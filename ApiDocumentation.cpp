#include "ApiDocumentation.h"

#include <drogon/drogon.h>

namespace mirage::gateway
{
void registerApiDocumentation(const std::filesystem::path &directory)
{
    using namespace drogon;
    using Reply = std::function<void(const HttpResponsePtr &)>;
    const auto serve = [&directory](const char *route, const char *file, ContentType type) {
        const auto path = (directory / file).string();
        app().registerHandler(route, [path, type](const HttpRequestPtr &request, Reply &&reply) {
            auto response = HttpResponse::newFileResponse(path, "", type, "", request);
            response->addHeader("Cache-Control", "no-cache");
            response->addHeader("X-Content-Type-Options", "nosniff");
            response->addHeader("Referrer-Policy", "no-referrer");
            response->addHeader("Content-Security-Policy",
                "default-src 'none'; script-src 'self'; style-src 'self' 'unsafe-inline'; "
                "img-src 'self' data:; connect-src 'self'; frame-ancestors 'none'; "
                "base-uri 'none'; form-action 'none'");
            reply(response);
        }, {Get});
    };

    for (const auto *route : {"/docs", "/docs/"})
        serve(route, "index.html", CT_TEXT_HTML);
    for (const auto *route : {"/swagger", "/swagger/"})
        serve(route, "swagger.html", CT_TEXT_HTML);
    serve("/openapi.json", "openapi.json", CT_APPLICATION_JSON);
    serve("/docs/portal.css", "portal.css", CT_TEXT_CSS);
    serve("/docs/portal.js", "portal.js", CT_TEXT_JAVASCRIPT);
    serve("/docs/swagger-initializer.js", "swagger-initializer.js", CT_TEXT_JAVASCRIPT);
    serve("/docs/swagger-ui.css", "swagger-ui.css", CT_TEXT_CSS);
    serve("/docs/swagger-ui-bundle.js", "swagger-ui-bundle.js", CT_TEXT_JAVASCRIPT);
}
}
