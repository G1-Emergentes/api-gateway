#include "Routes.h"

#include <algorithm>
#include <iostream>

int main()
{
    using namespace mirage::gateway;
    using namespace drogon;
    struct RouteCase
    {
        const char *path;
        Service destination;
        HttpMethod method;
        bool allowed;
    };
    const RouteCase routes[] = {
        {"/api/v1/auth/login", Service::Iam, Post, true},
        {"/api/v1/auth/login", Service::Iam, Delete, false},
        {"/api/v1/auth/refresh", Service::Iam, Post, true},
        {"/api/v1/profiles/user-1/preferences", Service::Iam, Put, true},
        {"/api/v1/garments", Service::Closet, Get, true},
        {"/api/v1/garments/resolve", Service::Closet, Get, false},
        {"/api/v1/outfits/outfit-1/image-access", Service::Closet, Get, true},
        {"/api/v1/outfit-visualizations/job-1/image", Service::Closet, Get, true},
        {"/api/v1/conversations/chat-1/messages", Service::Recommendation, Post, true},
        {"/api/v1/recommendations/outfit-1/favorite", Service::Recommendation, Post, true},
        {"/api/v1/social/me", Service::Social, Get, true},
        {"/api/v1/social/me", Service::Social, Put, true},
        {"/api/v1/social/people", Service::Social, Get, true},
        {"/api/v1/social/people/user-1", Service::Social, Get, true},
        {"/api/v1/social/people/user-1/follow", Service::Social, Put, true},
        {"/api/v1/social/people/user-1/follow", Service::Social, Delete, true},
        {"/api/v1/social/posts", Service::Social, Get, true},
        {"/api/v1/social/posts", Service::Social, Post, true},
        {"/api/v1/social/posts/post-1", Service::Social, Get, true},
        {"/api/v1/social/posts/post-1", Service::Social, Delete, true},
        {"/api/v1/social/posts/post-1/like", Service::Social, Put, true},
        {"/api/v1/social/posts/post-1/save", Service::Social, Delete, true},
        {"/api/v1/social/posts/post-1/comments", Service::Social, Get, true},
        {"/api/v1/social/posts/post-1/comments", Service::Social, Post, true},
        {"/api/v1/social/comments/comment-1", Service::Social, Delete, true},
        {"/api/v1/social/comments/comment-1", Service::Social, Get, false},
        {"/api/v1/stores", Service::Store, Get, true},
        {"/api/v1/stores", Service::Store, Post, true},
        {"/api/v1/stores/store-1/catalog/images", Service::Store, Post, true},
        {"/api/v1/stores/store-1/catalog/images", Service::Store, Get, false},
        {"/api/v1/try-on/garments/models", Service::TryOn3d, Get, true},
        {"/api/v1/try-on/garments/garment-1/model/ar-fit", Service::TryOn3d, Put, true}
    };
    for (const auto &test : routes)
    {
        const auto *route = findRoute(test.path);
        if (!route || route->service != test.destination ||
            (std::find(route->methods.begin(), route->methods.end(), test.method) !=
               route->methods.end()) != test.allowed)
        {
            std::cerr << "Unexpected route or method: " << test.path << '\n';
            return 1;
        }
    }
    for (const auto *path : {"/api/v1/garments-private", "/api/v1/garments/%2e%2e",
                            "/api/v1/try-on/generate", "/api/v1/social/health",
                            "/api/v1/social/posts/post-1/report", "/openapi.json"})
    {
        if (findRoute(path))
        {
            std::cerr << "Unexpected exposed route: " << path << '\n';
            return 1;
        }
    }
}
