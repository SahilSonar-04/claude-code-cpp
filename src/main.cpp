#include <array>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include <cpr/cpr.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// Execute bash command and capture stdout + stderr
std::string run_command(const std::string &command)
{
    std::array<char, 128> buffer;

    std::string result;

    // Redirect stderr to stdout
    std::string full_command =
        command + " 2>&1";

    FILE *pipe = popen(full_command.c_str(), "r");

    if (!pipe)
    {
        return "Error: Failed to execute command";
    }

    while (fgets(buffer.data(),
                 buffer.size(),
                 pipe) != nullptr)
    {
        result += buffer.data();
    }

    int return_code = pclose(pipe);

    if (return_code != 0 && result.empty())
    {
        result =
            "Command failed with code: " +
            std::to_string(return_code);
    }

    return result;
}

int main(int argc, char *argv[])
{
    if (argc < 3 || std::string(argv[1]) != "-p")
    {
        std::cerr
            << "Expected first argument to be '-p'"
            << std::endl;

        return 1;
    }

    std::string prompt = argv[2];

    if (prompt.empty())
    {
        std::cerr
            << "Prompt must not be empty"
            << std::endl;

        return 1;
    }

    const char *api_key_env =
        std::getenv("OPENROUTER_API_KEY");

    const char *base_url_env =
        std::getenv("OPENROUTER_BASE_URL");

    std::string api_key =
        api_key_env ? api_key_env : "";

    std::string base_url =
        base_url_env
            ? base_url_env
            : "https://openrouter.ai/api/v1";

    if (api_key.empty())
    {
        std::cerr
            << "OPENROUTER_API_KEY is not set"
            << std::endl;

        return 1;
    }

    // Conversation history
    json messages = json::array();

    messages.push_back({
        {"role", "user"},
        {"content", prompt}
    });

    // Tool definitions
    json tools = json::array({

        // READ TOOL
        {
            {"type", "function"},
            {"function",
             {
                 {"name", "Read"},
                 {"description", "Read and return the contents of a file"},
                 {"parameters",
                  {
                      {"type", "object"},
                      {"properties",
                       {
                           {"file_path",
                            {
                                {"type", "string"},
                                {"description", "The path to the file to read"}
                            }}
                       }},
                      {"required", json::array({"file_path"})}
                  }}
             }}
        },

        // WRITE TOOL
        {
            {"type", "function"},
            {"function",
             {
                 {"name", "Write"},
                 {"description", "Write content to a file"},
                 {"parameters",
                  {
                      {"type", "object"},
                      {"properties",
                       {
                           {"file_path",
                            {
                                {"type", "string"},
                                {"description", "The path of the file to write to"}
                            }},

                           {"content",
                            {
                                {"type", "string"},
                                {"description", "The content to write to the file"}
                            }}
                       }},
                      {"required", json::array({"file_path", "content"})}
                  }}
             }}
        },

        // BASH TOOL
        {
            {"type", "function"},
            {"function",
             {
                 {"name", "Bash"},
                 {"description", "Execute a shell command"},
                 {"parameters",
                  {
                      {"type", "object"},
                      {"properties",
                       {
                           {"command",
                            {
                                {"type", "string"},
                                {"description", "The command to execute"}
                            }}
                       }},
                      {"required", json::array({"command"})}
                  }}
             }}
        }

    });

    // Agent loop
    while (true)
    {
        json request_body = {
            {"model", "anthropic/claude-haiku-4.5"},
            {"messages", messages},
            {"tools", tools}
        };

        cpr::Response response = cpr::Post(
            cpr::Url{base_url + "/chat/completions"},
            cpr::Header{
                {"Authorization", "Bearer " + api_key},
                {"Content-Type", "application/json"}},
            cpr::Body{request_body.dump()});

        if (response.status_code != 200)
        {
            std::cerr
                << "HTTP error: "
                << response.status_code
                << std::endl;

            std::cerr
                << response.text
                << std::endl;

            return 1;
        }

        json result;

        try
        {
            result =
                json::parse(response.text);
        }
        catch (const std::exception &e)
        {
            std::cerr
                << "Failed to parse JSON response: "
                << e.what()
                << std::endl;

            return 1;
        }

        if (!result.contains("choices") ||
            result["choices"].empty())
        {
            std::cerr
                << "No choices in response"
                << std::endl;

            return 1;
        }

        json choice =
            result["choices"][0];

        json message =
            choice["message"];

        // Save assistant response
        messages.push_back(message);

        bool has_tool_calls =
            message.contains("tool_calls") &&
            !message["tool_calls"].empty();

        // Final response
        if (!has_tool_calls)
        {
            if (message.contains("content") &&
                !message["content"].is_null())
            {
                std::cout
                    << message["content"]
                           .get<std::string>();
            }

            break;
        }

        // Execute tool calls
        for (const auto &tool_call :
             message["tool_calls"])
        {
            std::string function_name =
                tool_call["function"]["name"]
                    .get<std::string>();

            json function_args;

            try
            {
                function_args =
                    json::parse(
                        tool_call["function"]["arguments"]
                            .get<std::string>());
            }
            catch (const std::exception &e)
            {
                function_args =
                    json::object();
            }

            std::string tool_result;

            // READ TOOL
            if (function_name == "Read")
            {
                if (!function_args.contains("file_path"))
                {
                    tool_result =
                        "Error: Missing file_path";
                }
                else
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
            }

            // WRITE TOOL
            else if (function_name == "Write")
            {
                if (!function_args.contains("file_path") ||
                    !function_args.contains("content"))
                {
                    tool_result =
                        "Error: Missing arguments";
                }
                else
                {
                    std::string path =
                        function_args["file_path"]
                            .get<std::string>();

                    std::string content =
                        function_args["content"]
                            .get<std::string>();

                    std::ofstream f(path);

                    if (!f)
                    {
                        tool_result =
                            "Error: Could not write file";
                    }
                    else
                    {
                        f << content;

                        f.close();

                        tool_result =
                            "File written successfully";
                    }
                }
            }

            // BASH TOOL
            else if (function_name == "Bash")
            {
                if (!function_args.contains("command"))
                {
                    tool_result =
                        "Error: Missing command";
                }
                else
                {
                    std::string command =
                        function_args["command"]
                            .get<std::string>();

                    tool_result =
                        run_command(command);

                    // Empty successful output
                    if (tool_result.empty())
                    {
                        tool_result =
                            "Command executed successfully";
                    }
                }
            }

            else
            {
                tool_result =
                    "Unknown tool";
            }

            // Add tool result back into conversation
            messages.push_back({
                {"role", "tool"},
                {"tool_call_id", tool_call["id"]},
                {"content", tool_result}
            });
        }
    }

    return 0;
}