#include "ApiDocumentation.h"
#include "Routes.h"

#include <drogon/drogon.h>
#include <drogon/utils/Utilities.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <stdexcept>
#include <string_view>

namespace mirage::gateway
{
namespace
{
using namespace drogon;
using Clock = std::chrono::steady_clock;
using Reply = std::function<void(const HttpResponsePtr &)>;

std::string setting(const char *name, std::string fallback)
{
    const char *value = std::getenv(name);
    return value && *value ? std::string(value) : std::move(fallback);
}

unsigned number(const char *name, unsigned fallback, unsigned max)
{
    const auto value = setting(name, std::to_string(fallback));
    unsigned result = 0;
    const auto end = value.data() + value.size();
    const auto parsed = std::from_chars(value.data(), end, result);
    if (parsed.ec != std::errc{} || parsed.ptr != end || result == 0 || result > max)
        throw std::invalid_argument(std::string("Invalid ") + name);
    return result;
}

struct Destination
{
    Destination(const char *service, const char *originSetting, const char *originDefault,
                const char *timeoutSetting, unsigned timeoutDefault)
        : name(service), timeout(number(timeoutSetting, timeoutDefault, 900))
    {
        const auto origin = setting(originSetting, originDefault);
        static const std::regex originPattern(R"(https?://[A-Za-z0-9.-]+(:[0-9]{1,5})?)");
        if (!std::regex_match(origin, originPattern))
            throw std::invalid_argument(std::string("Invalid origin in ") + originSetting);
        const auto port = origin.find_last_of(':');
        if (port > origin.find("//"))
        {
            const auto value = std::stoul(origin.substr(port + 1));
            if (value == 0 || value > 65535)
                throw std::invalid_argument(std::string("Invalid port in ") + originSetting);
        }
        for (auto &client : clients)
            client = HttpClient::newHttpClient(origin);
    }

    HttpClientPtr client(bool slow)
    {
        // Give short calls and longer operations separate persistent connections.
        auto &counter = slow ? nextSlow : nextFast;
        const auto lane = counter.fetch_add(1, std::memory_order_relaxed) % 2;
        return clients[lane + (slow ? 2 : 0)];
    }

    const char *name;
    unsigned timeout;
    std::array<HttpClientPtr, 4> clients;
    std::atomic<unsigned> nextFast{0};
    std::atomic<unsigned> nextSlow{0};
};

HttpResponsePtr error(HttpStatusCode status, const char *code, const char *message)
{
    Json::Value result;
    result["error"]["code"] = code;
    result["error"]["message"] = message;
    auto response = HttpResponse::newHttpJsonResponse(result);
    response->setStatusCode(status);
    response->addHeader("cache-control", "no-store");
    return response;
}

template <typename Message>
bool connectionHeader(const Message &message, std::string_view name)
{
    std::string_view fields = message->getHeader("connection");
    while (!fields.empty())
    {
        const auto comma = fields.find(',');
        auto field = fields.substr(0, comma);
        const auto start = field.find_first_not_of(" \t");
        if (start != std::string_view::npos)
        {
            field = field.substr(start, field.find_last_not_of(" \t") - start + 1);
            if (field.size() == name.size() && std::equal(field.begin(), field.end(), name.begin(),
                    [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }))
                return true;
        }
        if (comma == std::string_view::npos)
            break;
        fields.remove_prefix(comma + 1);
    }
    return false;
}

template <typename Source, typename Target, std::size_t N>
void copyHeaders(const Source &source, const Target &target, const char *const (&names)[N])
{
    for (const auto *name : names)
    {
        const auto &value = source->getHeader(name);
        if (!value.empty() && !connectionHeader(source, name))
            target->addHeader(name, value);
    }
    const auto &type = source->getHeader("content-type");
    if (!type.empty() && !connectionHeader(source, "content-type"))
        target->setContentTypeString(type);
}

HttpRequestPtr proxyRequest(const HttpRequestPtr &incoming)
{
    static constexpr const char *headers[] = {
        "authorization", "accept", "accept-language", "content-encoding", "idempotency-key",
        "range", "if-range", "if-match", "if-none-match", "if-modified-since", "if-unmodified-since"
    };
    auto request = HttpRequest::newHttpRequest();
    request->setMethod(incoming->method());
    request->setPathEncode(false);
    auto path = incoming->getOriginalPath();
    if (!incoming->query().empty())
        path += "?" + incoming->query();
    request->setPath(std::move(path));
    copyHeaders(incoming, request, headers);
    request->setBody(std::string(incoming->body()));
    return request;
}

HttpResponsePtr proxyResponse(const HttpResponsePtr &upstream)
{
    static constexpr const char *headers[] = {
        "www-authenticate", "location", "retry-after", "cache-control", "expires",
        "etag", "last-modified", "vary", "accept-ranges", "content-range",
        "content-disposition", "content-encoding", "x-model-variant", "allow"
    };
    auto response = HttpResponse::newHttpResponse();
    response->setStatusCode(upstream->statusCode());
    response->setContentTypeCode(CT_NONE);
    copyHeaders(upstream, response, headers);
    response->setBody(std::string(upstream->body()));
    return response;
}

class Gateway
{
  public:
    void handle(const HttpRequestPtr &request, Reply &&reply)
    {
        const auto id = utils::getUuid();
        const auto *route = findRoute(request->getOriginalPath());
        if (!route || (route->service == Service::TryOn3d && !tryOn3dEnabled_))
        {
            auto response = error(k404NotFound, "ROUTE_NOT_FOUND", "Unknown gateway route.");
            response->addHeader("x-request-id", id);
            reply(response);
            return;
        }
        if (std::find(route->methods.begin(), route->methods.end(), request->method()) ==
            route->methods.end())
        {
            auto response = error(k405MethodNotAllowed, "METHOD_NOT_ALLOWED", "Method not allowed.");
            std::string allowed;
            for (const auto method : route->methods)
            {
                if (!allowed.empty())
                    allowed += ", ";
                allowed += to_string(method);
            }
            response->addHeader("allow", allowed);
            response->addHeader("x-request-id", id);
            reply(response);
            return;
        }
        auto &destination = destinations_[static_cast<std::size_t>(route->service)];
        auto outgoing = proxyRequest(request);
        outgoing->addHeader("x-request-id", id);
        const auto start = Clock::now();
        destination.client(route->slow && request->method() == Post)->sendRequest(
            outgoing, [start, id, route, target = destination.name, reply = std::move(reply)](
                          ReqResult result, const HttpResponsePtr &upstream) {
                HttpResponsePtr response;
                if (result == ReqResult::Ok && upstream)
                    response = proxyResponse(upstream);
                else if (result == ReqResult::Timeout)
                    response = error(k504GatewayTimeout, "UPSTREAM_TIMEOUT", "Service took too long to respond.");
                else
                    response = error(k502BadGateway, "UPSTREAM_UNAVAILABLE", "Service unavailable.");

                response->addHeader("x-request-id", id);
                const auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
                LOG_INFO << "request_id=" << id << " route=" << route->label << " upstream=" << target
                         << " status=" << static_cast<int>(response->statusCode()) << " duration_ms=" << duration.count();
                reply(response);
            }, route->service == Service::Closet && route->slow ? visualizationTimeout_ : destination.timeout);
    }

  private:
    const bool tryOn3dEnabled_ = setting("GATEWAY_TRYON3D_ENABLED", "false") == "true";
    const unsigned visualizationTimeout_ = number("GATEWAY_VISUALIZATION_TIMEOUT", 55, 900);
    Destination destinations_[static_cast<std::size_t>(Service::Count)]{
        {"iam", "GATEWAY_IAM_ORIGIN", "http://127.0.0.1:8080", "GATEWAY_IAM_TIMEOUT", 15},
        {"closet", "GATEWAY_CLOSET_ORIGIN", "http://127.0.0.1:8081", "GATEWAY_CLOSET_TIMEOUT", 18},
        {"recommendation", "GATEWAY_RECOMMENDATION_ORIGIN", "http://127.0.0.1:8085", "GATEWAY_RECOMMENDATION_TIMEOUT", 170},
        {"try-on-3d", "GATEWAY_TRYON3D_ORIGIN", "http://127.0.0.1:8000", "GATEWAY_TRYON3D_TIMEOUT", 285},
        {"social", "GATEWAY_SOCIAL_ORIGIN", "http://127.0.0.1:8083", "GATEWAY_SOCIAL_TIMEOUT", 55},
        {"store", "GATEWAY_STORE_ORIGIN", "http://127.0.0.1:8086", "GATEWAY_STORE_TIMEOUT", 50}
    };
};
}
}

int main(int, char **argv)
{
    using namespace drogon;
    using namespace mirage::gateway;
    try
    {
        const auto port = number("GATEWAY_PORT", 8088, 65535);
        const auto address = setting("GATEWAY_HOST", "127.0.0.1");
        if (address != "127.0.0.1" && address != "0.0.0.0")
            throw std::invalid_argument("GATEWAY_HOST must be 127.0.0.1 or 0.0.0.0");
        Gateway gateway;
        app().setClientMaxBodySize(16 * 1024 * 1024)
            .setDocumentRoot("./out/empty")
            .addListener(address, static_cast<uint16_t>(port))
            .registerHandler("/health", [](const HttpRequestPtr &, Reply &&reply) {
                Json::Value body;
                body["status"] = "ok";
                body["service"] = "mirage-api-gateway";
                reply(HttpResponse::newHttpJsonResponse(body));
            }, {Get});
        app().registerHandlerViaRegex("^/.*$", [&gateway](const HttpRequestPtr &request, Reply &&reply) {
            gateway.handle(request, std::move(reply));
        });
        registerApiDocumentation(std::filesystem::absolute(argv[0]).parent_path() / "docs");
        app().run();
    }
    catch (const std::exception &exception)
    {
        LOG_ERROR << exception.what();
        return 1;
    }
}
