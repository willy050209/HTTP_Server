// filepath: src/detail/router.hpp
/**
 * @file router.hpp
 * @brief Zero-allocation path-compressed Radix Tree HTTP router with dynamic parameter support.
 *        零配置路徑壓縮 Radix Tree HTTP 路由引擎，支援靜態前綴壓縮與動態路徑參數。
 */
#pragma once

#include "openapi.hpp"

namespace httplib23 {

// ============================================================================
// 5. High Performance Zero-Allocation Compressed Radix Tree Router
// ============================================================================

/// <summary>
/// Non-owning view of a captured path parameter name and value (zero heap allocation).
/// 擷取之路徑參數鍵值對唯讀視圖（零堆積配置）。
/// </summary>
struct ParamView {
    string_view name{};
    string_view value{};
};

class Router {
private:
    struct RadixNode {
        std::string prefix{};
        std::string param_name{};
        bool is_param{false};
        std::unordered_map<Method, RouteEntry> handlers{};
        std::vector<std::unique_ptr<RadixNode>> static_children{};
        std::unique_ptr<RadixNode> param_child{};
    };

    struct PatternToken {
        std::string text{};
        bool is_param{false};
    };

    RadixNode m_root{};
    std::vector<RouteEntry> m_routes_flat{};

    /// <summary>
    /// Computes the longest common prefix length between two string views.
    /// 計算兩個 string_view 之最長共同前綴長度。
    /// </summary>
    COMPAT_NODISCARD static auto common_prefix_len(const string_view a, const string_view b) noexcept -> std::size_t {
        const std::size_t n = (a.size() < b.size()) ? a.size() : b.size();
        std::size_t i = 0;
        while (i < n && a[i] == b[i]) {
            ++i;
        }
        return i;
    }

    /// <summary>
    /// Tokenizes a route pattern into alternating literal runs and parameter captures.
    /// 將路由樣式切分為交替之靜態字面區段與動態參數區段。
    /// </summary>
    COMPAT_NODISCARD static auto tokenize_pattern(const string_view pattern) -> std::vector<PatternToken> {
        std::vector<PatternToken> tokens;
        std::size_t i = 0;
        std::string literal;

        while (i < pattern.size()) {
            if (pattern[i] == '{') {
                const std::size_t close = pattern.find('}', i + 1);
                if (close != string_view::npos) {
                    if (!literal.empty()) {
                        tokens.push_back(PatternToken{std::move(literal), false});
                        literal.clear();
                    }
                    tokens.push_back(PatternToken{std::string(pattern.substr(i + 1, close - i - 1)), true});
                    i = close + 1;
                    continue;
                }
            } else if (pattern[i] == ':' && (i == 0 || pattern[i - 1] == '/')) {
                const std::size_t slash = pattern.find('/', i + 1);
                const std::size_t end = (slash == string_view::npos) ? pattern.size() : slash;
                if (!literal.empty()) {
                    tokens.push_back(PatternToken{std::move(literal), false});
                    literal.clear();
                }
                tokens.push_back(PatternToken{std::string(pattern.substr(i + 1, end - i - 1)), true});
                i = end;
                continue;
            }
            literal.push_back(pattern[i]);
            ++i;
        }

        if (!literal.empty()) {
            tokens.push_back(PatternToken{std::move(literal), false});
        }
        return tokens;
    }

    /// <summary>
    /// Inserts a static literal run into the radix tree, splitting existing edges on shared prefix.
    /// 將靜態字面區段插入 Radix Tree，於共同前綴處自動分裂既有節點。
    /// </summary>
    static auto insert_static(RadixNode* parent, const string_view literal) -> RadixNode* {
        string_view remaining = literal;
        RadixNode* current = parent;

        while (!remaining.empty()) {
            RadixNode* match_child = nullptr;
            std::size_t lcp = 0;

            for (auto& child : current->static_children) {
                const std::size_t c = common_prefix_len(child->prefix, remaining);
                if (c > 0) {
                    match_child = child.get();
                    lcp = c;
                    break;
                }
            }

            if (!match_child) {
                auto node = std::make_unique<RadixNode>();
                node->prefix = std::string(remaining);
                RadixNode* ptr = node.get();
                current->static_children.push_back(std::move(node));
                return ptr;
            }

            if (lcp < match_child->prefix.size()) {
                // Split existing compressed edge at lcp while preserving node handle references.
                // 於共同前綴長度 lcp 處分裂既有壓縮邊，並保留既有 RouteEntry 參考有效性。
                auto split_tail = std::make_unique<RadixNode>();
                split_tail->prefix = match_child->prefix.substr(lcp);
                split_tail->handlers = std::move(match_child->handlers);
                split_tail->static_children = std::move(match_child->static_children);
                split_tail->param_child = std::move(match_child->param_child);
                split_tail->param_name = std::move(match_child->param_name);

                match_child->prefix.resize(lcp);
                match_child->handlers.clear();
                match_child->static_children.clear();
                match_child->param_child.reset();
                match_child->param_name.clear();
                match_child->static_children.push_back(std::move(split_tail));
            }

            remaining = remaining.substr(lcp);
            current = match_child;
        }
        return current;
    }

    auto collect_routes_recursive(const RadixNode* node, std::vector<RouteEntry>& routes) const -> void {
        for (const auto& pair : node->handlers) {
            routes.push_back(pair.second);
        }
        for (const auto& child : node->static_children) {
            collect_routes_recursive(child.get(), routes);
        }
        if (node->param_child) {
            collect_routes_recursive(node->param_child.get(), routes);
        }
    }

    COMPAT_NODISCARD static auto match_node(
        const RadixNode* node,
        const string_view remaining,
        const Method method,
        HandlerFunc& out_handler,
        ParamView* out_params,
        const std::size_t max_params,
        std::size_t& out_count,
        const bool allow_get_fallback
    ) noexcept -> bool {
        if (remaining.empty()) {
            const auto it = node->handlers.find(method);
            if (it != node->handlers.end()) {
                out_handler = it->second.handler;
                return true;
            }
            if (allow_get_fallback && method == Method::HEAD) {
                const auto get_it = node->handlers.find(Method::GET);
                if (get_it != node->handlers.end()) {
                    out_handler = get_it->second.handler;
                    return true;
                }
            }
            return false;
        }

        // Priority 1: Static compressed prefix children (exact literal beats wildcard param).
        // 優先權 1：靜態壓縮前綴子節點（精確字面匹配優先於動態參數）。
        for (const auto& child : node->static_children) {
            const string_view pfx(child->prefix);
            if (remaining.size() >= pfx.size() &&
                std::memcmp(remaining.data(), pfx.data(), pfx.size()) == 0) {
                const std::size_t saved_count = out_count;
                if (match_node(child.get(), remaining.substr(pfx.size()), method,
                               out_handler, out_params, max_params, out_count, allow_get_fallback)) {
                    return true;
                }
                out_count = saved_count;
            }
        }

        // Priority 2: Dynamic parameter child capturing until next '/' or end.
        // 優先權 2：動態參數子節點，擷取至下一個 '/' 或結尾。
        if (node->param_child) {
            const std::size_t slash = remaining.find('/');
            const std::size_t seg_len = (slash == string_view::npos) ? remaining.size() : slash;
            if (seg_len > 0) {
                const std::size_t saved_count = out_count;
                if (out_params && out_count < max_params) {
                    out_params[out_count] = ParamView{
                        string_view(node->param_child->param_name),
                        remaining.substr(0, seg_len)
                    };
                    ++out_count;
                }
                if (match_node(node->param_child.get(), remaining.substr(seg_len), method,
                               out_handler, out_params, max_params, out_count, allow_get_fallback)) {
                    return true;
                }
                out_count = saved_count;
            }
        }

        return false;
    }

public:
    /// <summary>
    /// Registers a route handler under the given HTTP method and path pattern.
    /// 註冊指定 HTTP 動詞與路徑樣式之路由處理器。
    /// </summary>
    auto add_route(const Method method, std::string path, std::string summary = "") -> RouteEntry& {
        if (path.empty() || path[0] != '/') {
            throw std::invalid_argument("Route path must start with '/'");
        }

        const auto tokens = tokenize_pattern(path);
        RadixNode* current = &m_root;

        for (const auto& tok : tokens) {
            if (!tok.is_param) {
                current = insert_static(current, tok.text);
            } else {
                if (!current->param_child) {
                    auto pnode = std::make_unique<RadixNode>();
                    pnode->is_param = true;
                    pnode->param_name = tok.text;
                    current->param_child = std::move(pnode);
                } else if (current->param_child->param_name != tok.text) {
                    current->param_child->param_name = tok.text;
                }
                current = current->param_child.get();
            }
        }

        RouteEntry entry;
        entry.meta.method = method;
        entry.meta.pattern = path;
        entry.meta.summary = std::move(summary);

        current->handlers[method] = entry;
        m_routes_flat.push_back(entry);
        return current->handlers[method];
    }

    /// <summary>
    /// Zero-allocation route matching writing captured parameter views into a caller-owned buffer.
    /// 零配置路由匹配，將擷取之路徑參數視圖寫入呼叫端提供的緩衝區。
    /// </summary>
    COMPAT_NODISCARD auto match_views(
        const Method method,
        const string_view path,
        HandlerFunc& out_handler,
        ParamView* out_params,
        const std::size_t max_params,
        std::size_t& out_count,
        const bool allow_get_fallback = false
    ) const noexcept -> bool {
        out_count = 0;
        if (path.empty()) return false;
        return match_node(&m_root, path, method, out_handler, out_params, max_params, out_count, allow_get_fallback);
    }

    /// <summary>
    /// Backwards-compatible route matching populating a std::unordered_map of path parameters.
    /// 向下相容之路由匹配介面，將擷取之路徑參數填入 std::unordered_map。
    /// </summary>
    COMPAT_NODISCARD auto match(
        const Method method,
        const string_view path,
        HandlerFunc& out_handler,
        std::unordered_map<std::string, std::string>& out_params,
        const bool allow_get_fallback = false
    ) const -> bool {
        static constexpr std::size_t MAX_STACK_PARAMS = 16;
        ParamView views[MAX_STACK_PARAMS]{};
        std::size_t count = 0;
        const bool ok = match_views(method, path, out_handler, views, MAX_STACK_PARAMS, count, allow_get_fallback);
        if (ok) {
            for (std::size_t i = 0; i < count; ++i) {
                out_params[std::string(views[i].name)] = std::string(views[i].value);
            }
        }
        return ok;
    }

    /// <summary>
    /// Returns metadata entries for all registered routes (used by OpenAPI generator).
    /// 回傳所有已註冊路由之元資料清單（供 OpenAPI 產生器使用）。
    /// </summary>
    COMPAT_NODISCARD auto get_routes() const -> std::vector<RouteEntry> {
        std::vector<RouteEntry> routes;
        collect_routes_recursive(&m_root, routes);
        return routes;
    }
};

} // namespace httplib23
