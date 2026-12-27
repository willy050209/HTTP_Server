// filepath: src/detail/router.hpp
/**
 * @file router.hpp
 * @brief High-performance HTTP route matching engine supporting dynamic path parameters.
 *        高效能 HTTP 路由匹配引擎，支援靜態路徑與動態路徑參數。
 */
#pragma once

#include "openapi.hpp"

namespace httplib23 {

// ============================================================================
// 5. High Performance Router Engine
// ============================================================================

class Router {
private:
    struct Segment {
        std::string name;
        bool is_param = false;
    };

    struct RouteNode {
        std::string path_segment;
        bool is_param = false;
        std::string param_name;
        std::unordered_map<Method, RouteEntry> handlers;
        std::vector<std::unique_ptr<RouteNode>> children;
    };

    RouteNode m_root;
    std::vector<RouteEntry> m_routes_flat;

    HTTPLIB23_NODISCARD static std::vector<Segment> parse_path(const string_view path) {
        std::vector<Segment> segments;
        size_t start = 0;
        while (start < path.size()) {
            while (start < path.size() && path[start] == '/') ++start;
            if (start >= path.size()) break;
            const size_t end = path.find('/', start);
            const string_view seg_sv = path.substr(start, (end == string_view::npos ? path.size() : end) - start);
            
            Segment seg;
            if (detail::starts_with(seg_sv, '{') && detail::ends_with(seg_sv, '}')) {
                seg.is_param = true;
                seg.name = std::string(seg_sv.substr(1, seg_sv.size() - 2));
            } else if (detail::starts_with(seg_sv, ':')) {
                seg.is_param = true;
                seg.name = std::string(seg_sv.substr(1));
            } else {
                seg.is_param = false;
                seg.name = std::string(seg_sv);
            }
            segments.push_back(std::move(seg));
            if (end == string_view::npos) break;
            start = end + 1;
        }
        return segments;
    }

public:
    RouteEntry& add_route(const Method method, std::string path, std::string summary = "") {
        if (path.empty() || path[0] != '/') {
            throw std::invalid_argument("Route path must start with '/'");
        }
        const auto segments = parse_path(path);
        RouteNode* current = &m_root;

        for (const auto& seg : segments) {
            RouteNode* found = nullptr;
            for (auto& child : current->children) {
                if (child->is_param == seg.is_param && (seg.is_param || child->path_segment == seg.name)) {
                    found = child.get();
                    break;
                }
            }

            if (!found) {
                auto new_node = std::make_unique<RouteNode>();
                new_node->is_param = seg.is_param;
                if (seg.is_param) {
                    new_node->param_name = seg.name;
                } else {
                    new_node->path_segment = seg.name;
                }
                found = new_node.get();
                current->children.push_back(std::move(new_node));
            }
            current = found;
        }

        RouteEntry entry;
        entry.meta.method = method;
        entry.meta.pattern = path;
        entry.meta.summary = std::move(summary);
        
        current->handlers[method] = entry;
        m_routes_flat.push_back(entry);
        return current->handlers[method];
    }

    HTTPLIB23_NODISCARD bool match(const Method method, const string_view path, HandlerFunc& out_handler, std::unordered_map<std::string, std::string>& out_params) const {
        const auto segments = parse_path(path);
        return match_recursive(&m_root, segments, 0, method, out_handler, out_params);
    }

    HTTPLIB23_NODISCARD std::vector<RouteEntry> get_routes() const {
        std::vector<RouteEntry> routes;
        collect_routes_recursive(&m_root, routes);
        return routes;
    }

private:
    void collect_routes_recursive(const RouteNode* node, std::vector<RouteEntry>& routes) const {
        for (const auto& pair : node->handlers) {
            routes.push_back(pair.second);
        }
        for (const auto& child : node->children) {
            collect_routes_recursive(child.get(), routes);
        }
    }

private:
    bool match_recursive(const RouteNode* current, const std::vector<Segment>& segments, const size_t index, const Method method, HandlerFunc& out_handler, std::unordered_map<std::string, std::string>& out_params) const {
        if (index == segments.size()) {
            const auto it = current->handlers.find(method);
            if (it != current->handlers.end()) {
                out_handler = it->second.handler;
                return true;
            }
            return false;
        }

        const auto& seg = segments[index];
        for (const auto& child : current->children) {
            if (!child->is_param && child->path_segment == seg.name) {
                if (match_recursive(child.get(), segments, index + 1, method, out_handler, out_params)) {
                    return true;
                }
            } else if (child->is_param) {
                out_params[child->param_name] = seg.name;
                if (match_recursive(child.get(), segments, index + 1, method, out_handler, out_params)) {
                    return true;
                }
                out_params.erase(child->param_name);
            }
        }
        return false;
    }
};

} // namespace httplib23
