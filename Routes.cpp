#include "Routes.h"

namespace mirage::gateway
{
namespace
{
using drogon::Delete;
using drogon::Get;
using drogon::Post;
using drogon::Put;
using S = Service;

// IDs in the current contracts fit a single URL segment.
const std::string id = "/[A-Za-z0-9_-]{1,128}";
const Route routes[] = {
    {S::Iam, "auth", std::regex("/api/v1/auth/(register|login|google|refresh|logout|forgot-password|resend-verification|verify-email)"), {Post}, false},
    {S::Iam, "auth/me", std::regex("/api/v1/auth/me"), {Get}, false},
    {S::Iam, "auth/reset-password", std::regex("/api/v1/auth/reset-password"), {Put}, false},
    {S::Iam, "profiles", std::regex("/api/v1/profiles"), {Post}, false},
    {S::Iam, "profiles/:id", std::regex("/api/v1/profiles" + id), {Get, Put}, false},
    {S::Iam, "profiles/:id/settings", std::regex("/api/v1/profiles" + id + "/(preferences|measurements)"), {Get, Put}, false},

    {S::Closet, "garments/resolve", std::regex("/api/v1/garments/resolve"), {Post}, false},
    {S::Closet, "garments|outfits", std::regex("/api/v1/(garments|outfits)"), {Get, Post}, false},
    {S::Closet, "garments|outfits/:id", std::regex("/api/v1/(garments|outfits)" + id), {Get, Put, Delete}, false},
    {S::Closet, "closet/image-upload", std::regex("/api/v1/(garments|outfits)" + id + "/image-upload"), {Post}, false},
    {S::Closet, "closet/image", std::regex("/api/v1/(garments|outfits)" + id + "/image"), {Put}, false},
    {S::Closet, "closet/image-access", std::regex("/api/v1/(garments|outfits)" + id + "/image-access"), {Get}, false},
    {S::Closet, "outfit-visualizations", std::regex("/api/v1/outfit-visualizations"), {Post}, true},
    {S::Closet, "outfit-visualizations/:id", std::regex("/api/v1/outfit-visualizations" + id + "(/image)?"), {Get}, false},

    {S::Store, "stores", std::regex("/api/v1/stores"), {Get, Post}, false},
    {S::Store, "store", std::regex("/api/v1/stores" + id), {Put}, false},
    {S::Store, "store catalog", std::regex("/api/v1/stores" + id + "/catalog"), {Get}, false},
    {S::Store, "catalog image upload", std::regex("/api/v1/stores" + id + "/catalog/images"), {Post}, false},
    {S::Store, "store catalog SKU", std::regex("/api/v1/stores" + id + "/catalog/by-sku/[A-Za-z0-9_.-]{1,64}"), {Put}, false},
    {S::Store, "store credentials", std::regex("/api/v1/stores" + id + "/api-keys"), {Post}, false},
    {S::Store, "store credential", std::regex("/api/v1/stores" + id + "/api-keys" + id), {Delete}, false},
    {S::Store, "catalog item", std::regex("/api/v1/catalog" + id), {Delete}, false},
    {S::Store, "catalog item action", std::regex("/api/v1/catalog" + id + "/(qr|wardrobe)"), {Post}, false},
    {S::Store, "QR redeem", std::regex("/api/v1/qr/redeem"), {Post}, false},
    {S::Store, "QR resolve", std::regex("/api/v1/qr/e_[A-Za-z0-9_-]{101}"), {Get}, false},

    {S::Recommendation, "recommendations", std::regex("/api/v1/recommendations"), {Get, Post}, true},
    {S::Recommendation, "recommendations/:id", std::regex("/api/v1/recommendations" + id), {Get}, false},
    {S::Recommendation, "recommendation feedback", std::regex("/api/v1/recommendations" + id + "/(favorite|reject)"), {Post}, false},
    {S::Recommendation, "conversations", std::regex("/api/v1/conversations"), {Get, Post}, false},
    {S::Recommendation, "conversations/:id", std::regex("/api/v1/conversations" + id), {Get}, false},
    {S::Recommendation, "conversations/:id/messages", std::regex("/api/v1/conversations" + id + "/messages"), {Post}, true},
    {S::Recommendation, "outfit-examples/search", std::regex("/api/v1/outfit-examples/search"), {Post}, false},

    {S::Social, "social/me", std::regex("/api/v1/social/me"), {Get, Put}, false},
    {S::Social, "social/people", std::regex("/api/v1/social/people(" + id + ")?"), {Get}, false},
    {S::Social, "social/follow", std::regex("/api/v1/social/people" + id + "/follow"), {Put, Delete}, false},
    {S::Social, "social/posts", std::regex("/api/v1/social/posts"), {Get, Post}, true},
    {S::Social, "social/posts/:id", std::regex("/api/v1/social/posts" + id), {Get, Delete}, false},
    {S::Social, "social/post marks", std::regex("/api/v1/social/posts" + id + "/(like|save)"), {Put, Delete}, false},
    {S::Social, "social/post comments", std::regex("/api/v1/social/posts" + id + "/comments"), {Get, Post}, false},
    {S::Social, "social/comments/:id", std::regex("/api/v1/social/comments" + id), {Delete}, false},

    {S::TryOn3d, "try-on/models", std::regex("/api/v1/try-on/garments/models"), {Get}, false},
    {S::TryOn3d, "try-on/model", std::regex("/api/v1/try-on/garments" + id + "/model"), {Get, Post}, true},
    {S::TryOn3d, "try-on/model assets", std::regex("/api/v1/try-on/garments" + id + "/model/(info|thumbnail)"), {Get}, false},
    {S::TryOn3d, "try-on/ar-fit", std::regex("/api/v1/try-on/garments" + id + "/model/ar-fit"), {Put}, false}
};
}

const Route *findRoute(const std::string &path)
{
    for (const auto &route : routes)
    {
        if (std::regex_match(path, route.path))
            return &route;
    }
    return nullptr;
}
}
