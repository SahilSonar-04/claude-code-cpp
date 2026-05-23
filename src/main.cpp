#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

#include <cpr/cpr.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int main(int argc, char *argv[])
{
    if (argc < 3 || std::string(argv[1]) != "-p")
    {
        std::cerr << "Expected first argument to be '-p'" << std::endl;
        return 1;
    }

    std::string prompt = argv[2];

    if (prompt.empty())
    {
        std::cerr << "Prompt must not be empty" << std::endl;
        return 1;
    }

    const char *api_key_env = std::getenv("OPENROUTER_API_KEY");
    const char *base_url_env = std::getenv("OPENROUTER_BASE_URL");

    std::string api_key = api_key_env ? api_key_env : "";
    std::string base_url = base_url_env
                               ? base_url_env
                               : "https://openrouter.ai/api/v1";

    if (api_key.empty())
    {
        std::cerr << "OPENROUTER_API_KEY is not set" << std::endl;
        return 1;
    }

    // Conversation history
    json messages = json::array();

    messages.push_back({{"role", "user"},
                        {"content", prompt}});

    // Tool definition
    json tools = json::array({{{"type", "function"},
                               {"function",
                                {{"name", "Read"},
                                 {"description", "Read and return the contents of a file"},
                                 {"parameters",
                                  {{"type", "object"},
                                   {"properties",
                                    {{"file_path",
                                      {{"type", "string"},
                                       {"description", "Path to file"}}}}},
                                   {"required", json::array({"file_path"})}}}}}}});

    while (true)
    {
        json request_body = {
            {"model", "anthropic/claude-haiku-4.5"},
            {"messages", messages},
            {"tools", tools}};

        cpr::Response response = cpr::Post(
            cpr::Url{base_url + "/chat/completions"},
            cpr::Header{
                {"Authorization", "Bearer " + api_key},
                {"Content-Type", "application/json"}},
            cpr::Body{request_body.dump()});

        if (response.status_code != 200)
        {
            std::cerr << "HTTP error: "
                      << response.status_code << std::endl;

            std::cerr << response.text << std::endl;

            return 1;
        }

        json result = json::parse(response.text);

        if (!result.contains("choices") ||
            result["choices"].empty())
        {
            std::cerr << "No choices in response" << std::endl;
            return 1;
        }

        json choice = result["choices"][0];
        json message = choice["message"];

        // Save assistant response
        messages.push_back(message);

        bool has_tool_calls =
            message.contains("tool_calls") &&
            !message["tool_calls"].empty();

        // Stop condition
        if (!has_tool_calls)
        {
            if (message.contains("content") &&
                !message["content"].is_null())
            {
                std::cout
                    << message["content"].get<std::string>();
            }

            break;
        }

        // Execute each tool call
        for (const auto &tool_call : message["tool_calls"])
        {
            std::string function_name =
                tool_call["function"]["name"]
                    .get<std::string>();

            json function_args =
                json::parse(
                    tool_call["function"]["arguments"]
                        .get<std::string>());

            std::string tool_result;

            if (function_name == "Read")
            {
                std::string path =
                    function_args["file_path"]
                        .get<std::string>();

                std::ifstream f(path);

                if (!f)
                {
                    tool_result =
                        "Error: Could not open file";
                }
                else
                {
                    tool_result = std::string(
                        std::istreambuf_iterator<char>(f),
                        std::istreambuf_iterator<char>());
                }
            }
            else
            {
                tool_result = "Unknown tool";
            }

            // Add tool result to conversation
            messages.push_back({{"role", "tool"},
                                {"tool_call_id", tool_call["id"]},
                                {"content", tool_result}});
        }
    }

    return 0;
}