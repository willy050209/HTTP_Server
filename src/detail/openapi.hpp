// filepath: src/detail/openapi.hpp
/**
 * @file openapi.hpp
 * @brief Route metadata, FluentRoute API, OpenAPI 3.0.3 generator, Swagger UI and Scalar UI.
 *        路由元資料、FluentRoute 鏈式 API、OpenAPI 3.0.3 產生器、Swagger UI 與 Scalar UI。
 */
#pragma once

#include "http_message.hpp"

namespace httplib23 {

// ============================================================================
// 4. OpenAPI & Swagger UI / Scalar UI Documentation Generator
// ============================================================================

struct ParameterMeta {
    std::string name;
    std::string description;
    bool required = true;
    std::string in_type = "query"; // "query", "path", "header"
    std::string data_type = "string";
};

struct ResponseMeta {
    int32_t status_code = 200;
    std::string description;
    std::string content_type = "application/json";
};

struct RequestBodyMeta {
    std::string description;
    std::string example_json;
    std::string schema_json;
    bool required = true;
    std::string content_type = "application/json";

    RequestBodyMeta() = default;
    RequestBodyMeta(std::string desc, std::string example = "", std::string schema = "", bool req = true, std::string c_type = "application/json")
        : description(std::move(desc)), example_json(std::move(example)), schema_json(std::move(schema)), required(req), content_type(std::move(c_type)) {}
};

struct RouteMeta {
    Method method = Method::GET;
    std::string pattern;
    std::string summary;
    std::string description;
    std::vector<std::string> tags;
    std::vector<ParameterMeta> parameters;
    optional<RequestBodyMeta> request_body;
    std::vector<ResponseMeta> responses;
};

struct RouteEntry {
    RouteMeta meta;
    HandlerFunc handler;
};

class FluentRoute {
private:
    RouteMeta& m_meta;
    HandlerFunc& m_handler;

public:
    FluentRoute(RouteMeta& meta, HandlerFunc& handler) noexcept : m_meta(meta), m_handler(handler) {}

    FluentRoute& tag(std::string tag_name) {
        m_meta.tags.push_back(std::move(tag_name));
        return *this;
    }

    FluentRoute& summary(std::string sum) {
        m_meta.summary = std::move(sum);
        return *this;
    }

    FluentRoute& description(std::string desc) {
        m_meta.description = std::move(desc);
        return *this;
    }

    FluentRoute& param(std::string name, std::string description = "", bool required = true, std::string in_type = "query", std::string data_type = "string") {
        ParameterMeta p;
        p.name = std::move(name);
        p.description = std::move(description);
        p.required = required;
        p.in_type = std::move(in_type);
        p.data_type = std::move(data_type);
        m_meta.parameters.push_back(std::move(p));
        return *this;
    }

    FluentRoute& body(std::string description, std::string example_json = "", std::string schema_json = "", bool required = true) {
        RequestBodyMeta rb;
        rb.description = std::move(description);
        rb.example_json = std::move(example_json);
        rb.schema_json = std::move(schema_json);
        rb.required = required;
        m_meta.request_body = std::move(rb);
        return *this;
    }

    FluentRoute& body(RequestBodyMeta rb) {
        m_meta.request_body = std::move(rb);
        return *this;
    }

    FluentRoute& response(int32_t status_code, std::string description, std::string content_type = "application/json") {
        ResponseMeta r;
        r.status_code = status_code;
        r.description = std::move(description);
        r.content_type = std::move(content_type);
        m_meta.responses.push_back(std::move(r));
        return *this;
    }

    void handle(HandlerFunc fn) {
        m_handler = std::move(fn);
    }
};

class OpenApiGenerator {
public:
    HTTPLIB23_NODISCARD static std::string generate_spec(const std::vector<RouteEntry>& routes, const string_view title = "httplib23 API", const string_view version = "1.0.0") {
        std::string json;
        json.reserve(4096);
        json += compat::format("{\n  \"openapi\": \"3.0.3\",\n  \"info\": {\n    \"title\": \"{}\",\n    \"version\": \"{}\"\n  },\n  \"paths\": {\n", detail::escape_json(title), detail::escape_json(version));

        std::map<std::string, std::vector<const RouteEntry*>> path_map;
        for (const auto& entry : routes) {
            path_map[entry.meta.pattern].push_back(&entry);
        }

        bool first_path = true;
        for (const auto& kv : path_map) {
            const auto& path = kv.first;
            const auto& entry_list = kv.second;
            if (!first_path) json += ",\n";
            first_path = false;

            std::string openapi_path = path;
            size_t pos = 0;
            while ((pos = openapi_path.find(':', pos)) != std::string::npos) {
                size_t end = openapi_path.find('/', pos);
                if (end == std::string::npos) end = openapi_path.size();
                std::string param_name = openapi_path.substr(pos + 1, end - pos - 1);
                openapi_path.replace(pos, end - pos, "{" + param_name + "}");
                pos += param_name.size() + 2;
            }

            json += compat::format("    \"{}\": {\n", detail::escape_json(openapi_path));
            bool first_method = true;
            for (const auto* entry_ptr : entry_list) {
                const auto& meta = entry_ptr->meta;
                if (!first_method) json += ",\n";
                first_method = false;

                const std::string method_lower = [] (string_view s) {
                    std::string res;
                    for (size_t i = 0; i < s.size(); ++i) res += static_cast<char>(std::tolower(static_cast<uint8_t>(s[i])));
                    return res;
                }(method_to_string(meta.method));

                json += compat::format("      \"{}\": {\n", method_lower);
                json += compat::format("        \"summary\": \"{}\",\n", detail::escape_json(meta.summary));
                json += compat::format("        \"description\": \"{}\"", detail::escape_json(meta.description));

                if (!meta.tags.empty()) {
                    json += ",\n        \"tags\": [";
                    for (size_t i = 0; i < meta.tags.size(); ++i) {
                        if (i > 0) json += ", ";
                        json += compat::format("\"{}\"", detail::escape_json(meta.tags[i]));
                    }
                    json += "]";
                }

                if (!meta.parameters.empty()) {
                    json += ",\n        \"parameters\": [\n";
                    for (size_t i = 0; i < meta.parameters.size(); ++i) {
                        const auto& p = meta.parameters[i];
                        if (i > 0) json += ",\n";
                        json += compat::format("          {\n            \"name\": \"{}\",\n            \"in\": \"{}\",\n            \"required\": {},\n            \"description\": \"{}\",\n            \"schema\": { \"type\": \"{}\" }\n          }", detail::escape_json(p.name), detail::escape_json(p.in_type), (p.required ? "true" : "false"), detail::escape_json(p.description), detail::escape_json(p.data_type));
                    }
                    json += "\n        ]";
                }

                if (meta.request_body.has_value()) {
                    const auto& rb = *meta.request_body;
                    json += ",\n        \"requestBody\": {\n";
                    if (!rb.description.empty()) {
                        json += compat::format("          \"description\": \"{}\",\n", detail::escape_json(rb.description));
                    }
                    json += compat::format("          \"required\": {},\n", (rb.required ? "true" : "false"));
                    const std::string content_type = rb.content_type.empty() ? "application/json" : rb.content_type;
                    json += compat::format("          \"content\": {\n            \"{}\": {\n", detail::escape_json(content_type));

                    const bool schema_valid = !rb.schema_json.empty() && detail::validate_json_syntax(rb.schema_json);
                    const std::string schema_val = schema_valid ? rb.schema_json : "{ \"type\": \"object\" }";
                    json += "              \"schema\": " + schema_val;

                    if (!rb.example_json.empty() && detail::validate_json_syntax(rb.example_json)) {
                        json += ",\n              \"example\": " + rb.example_json;
                    }
                    json += "\n            }\n          }\n        }";
                }

                json += ",\n        \"responses\": {\n";
                if (meta.responses.empty()) {
                    json += "          \"200\": { \"description\": \"OK\" }\n";
                } else {
                    for (size_t i = 0; i < meta.responses.size(); ++i) {
                        const auto& r = meta.responses[i];
                        if (i > 0) json += ",\n";
                        json += compat::format("          \"{}\": { \"description\": \"{}\" }", r.status_code, detail::escape_json(r.description));
                    }
                    json += "\n";
                }
                json += "        }\n";
                json += "      }";
            }
            json += "\n    }";
        }
        json += "\n  }\n}";
        return json;
    }
};

class SwaggerDocGenerator {
public:
    COMPAT_NODISCARD static auto generate_html(const string_view openapi_url, const string_view title = "Swagger UI") -> std::string {
        std::string html = "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n  <meta charset=\"UTF-8\">\n  <title>";
        html += detail::escape_html(title);
        html += "</title>\n  <link rel=\"stylesheet\" type=\"text/css\" href=\"https://unpkg.com/swagger-ui-dist@5/swagger-ui.css\" />\n  <style>\n    html { box-sizing: border-box; overflow-y: scroll; }\n    *, *:before, *:after { box-sizing: inherit; }\n    body { margin:0; background: #fafafa; }\n  </style>\n</head>\n<body>\n  <div id=\"swagger-ui\"></div>\n  <script src=\"https://unpkg.com/swagger-ui-dist@5/swagger-ui-bundle.js\" charset=\"UTF-8\"></script>\n  <script src=\"https://unpkg.com/swagger-ui-dist@5/swagger-ui-standalone-preset.js\" charset=\"UTF-8\"></script>\n  <script>\n    window.onload = function() {\n      window.ui = SwaggerUIBundle({\n        url: \"";
        html += detail::escape_js_string(openapi_url);
        html += "\",\n        dom_id: '#swagger-ui',\n        deepLinking: true,\n        presets: [\n          SwaggerUIBundle.presets.apis,\n          SwaggerUIStandalonePreset\n        ],\n        plugins: [\n          SwaggerUIBundle.plugins.DownloadUrl\n        ],\n        layout: \"StandaloneLayout\"\n      });\n    };\n  </script>\n</body>\n</html>";
        return html;
    }
};

class ScalarDocGenerator {
public:
    COMPAT_NODISCARD static auto generate_html(const string_view openapi_url, const string_view title = "Scalar API Reference") -> std::string {
        std::string html = "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n  <meta charset=\"UTF-8\">\n  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n  <title>";
        html += detail::escape_html(title);
        html += "</title>\n</head>\n<body>\n  <script id=\"api-reference\" data-url=\"";
        html += detail::escape_html(openapi_url);
        html += "\"></script>\n  <script src=\"https://cdn.jsdelivr.net/npm/@scalar/api-reference\"></script>\n</body>\n</html>";
        return html;
    }
};

} // namespace httplib23
