#include <iostream>
#include <sstream>
#include <termios.h>
#include <unistd.h>
#include <vector>

#include "io.hh"
#include "repl.hh"

namespace VSKS
{
    struct RawModeGuard
    {
        termios original{};
        bool active = false;

        RawModeGuard()
        {
            if (tcgetattr(STDIN_FILENO, &original) == 0)
            {
                termios raw = original;
                raw.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO | ISIG);
                raw.c_cc[VMIN] = 1;
                raw.c_cc[VTIME] = 0;

                if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0)
                {
                    active = true;
                }
            }
        }

        ~RawModeGuard()
        {
            if (active)
            {
                tcsetattr(STDIN_FILENO, TCSANOW, &original);
            }
        }
    };

    static bool read_line(
        const std::string& prompt,
        const std::vector<std::string>& history,
        std::string& out_line
    ) {
        if (!isatty(STDIN_FILENO))
        {
            if (!prompt.empty())
            {
                std::cout << prompt << std::flush;
            }

            return static_cast<bool>(std::getline(std::cin, out_line));
        }

        RawModeGuard raw_mode;

        if (!prompt.empty())
        {
            std::cout << prompt << std::flush;
        }

        std::string buffer;
        std::string draft;
        size_t cursor = 0;
        size_t history_index = history.size();

        auto redraw = [&]()
        {
            std::cout << "\r" << prompt << buffer << "\x1b[K";

            if (cursor < buffer.size())
            {
                std::cout << "\x1b[" << (buffer.size() - cursor) << "D";
            }

            std::cout << std::flush;
        };

        auto move_history_up = [&]()
        {
            if (history.empty() || history_index == 0)
            {
                return;
            }

            if (history_index == history.size())
            {
                draft = buffer;
            }

            --history_index;
            buffer = history[history_index];
            cursor = buffer.size();
            redraw();
        };

        auto move_history_down = [&]()
        {
            if (history_index >= history.size())
            {
                return;
            }

            ++history_index;

            if (history_index == history.size())
            {
                buffer = draft;
            }

            else
            {
                buffer = history[history_index];
            }

            cursor = buffer.size();
            redraw();
        };

        while (true)
        {
            char c = 0;
            ssize_t n = read(STDIN_FILENO, &c, 1);

            if (n <= 0)
            {
                std::cout << "\n" << std::flush;
                return false;
            }

            if (c == '\n' || c == '\r')
            {
                std::cout << "\n" << std::flush;
                out_line = buffer;
                return true;
            }

            if (c == 3)
            {
                std::cout << "\n" << std::flush;
                return false;
            }

            if (c == 4)
            {
                if (buffer.empty())
                {
                    std::cout << "\n" << std::flush;
                    return false;
                }

                if (cursor < buffer.size())
                {
                    buffer.erase(cursor, 1);
                    redraw();
                }

                continue;
            }

            if (c == 127 || c == 8)
            {
                if (cursor > 0)
                {
                    buffer.erase(cursor - 1, 1);
                    --cursor;
                    redraw();
                }

                continue;
            }

            if (c == 1)
            {
                cursor = 0;
                redraw();
                continue;
            }

            if (c == 5)
            {
                cursor = buffer.size();
                redraw();
                continue;
            }

            if (c == 21)
            {
                buffer.erase(0, cursor);
                cursor = 0;
                redraw();
                continue;
            }

            if (c == 11)
            {
                buffer.erase(cursor);
                redraw();
                continue;
            }

            if (c == 27)
            {
                char seq0 = 0;
                if (read(STDIN_FILENO, &seq0, 1) <= 0)
                {
                    continue;
                }

                if (seq0 == '[')
                {
                    char seq1 = 0;
                    if (read(STDIN_FILENO, &seq1, 1) <= 0)
                    {
                        continue;
                    }

                    if (seq1 == 'A')
                    {
                        move_history_up();
                    }

                    else if (seq1 == 'B')
                    {
                        move_history_down();
                    }

                    else if (seq1 == 'C')
                    {
                        if (cursor < buffer.size())
                        {
                            ++cursor;
                            redraw();
                        }
                    }

                    else if (seq1 == 'D')
                    {
                        if (cursor > 0)
                        {
                            --cursor;
                            redraw();
                        }
                    }

                    else if (seq1 == 'H')
                    {
                        cursor = 0;
                        redraw();
                    }

                    else if (seq1 == 'F')
                    {
                        cursor = buffer.size();
                        redraw();
                    }

                    else if (seq1 >= '0' && seq1 <= '9')
                    {
                        char seq2 = 0;
                        if (read(STDIN_FILENO, &seq2, 1) <= 0)
                        {
                            continue;
                        }

                        if (seq2 == '~')
                        {
                            if (seq1 == '3' && cursor < buffer.size())
                            {
                                buffer.erase(cursor, 1);
                                redraw();
                            }

                            else if (seq1 == '1' || seq1 == '7')
                            {
                                cursor = 0;
                                redraw();
                            }

                            else if (seq1 == '4' || seq1 == '8')
                            {
                                cursor = buffer.size();
                                redraw();
                            }
                        }

                        else
                        {
                            while (seq2 < 0x40 || seq2 > 0x7E)
                            {
                                if (read(STDIN_FILENO, &seq2, 1) <= 0)
                                {
                                    break;
                                }
                            }
                        }
                    }
                }

                else if (seq0 == 'O')
                {
                    char seq1 = 0;
                    if (read(STDIN_FILENO, &seq1, 1) <= 0)
                    {
                        continue;
                    }

                    if (seq1 == 'A')
                    {
                        move_history_up();
                    }

                    else if (seq1 == 'B')
                    {
                        move_history_down();
                    }

                    else if (seq1 == 'C')
                    {
                        if (cursor < buffer.size())
                        {
                            ++cursor;
                            redraw();
                        }
                    }

                    else if (seq1 == 'D')
                    {
                        if (cursor > 0)
                        {
                            --cursor;
                            redraw();
                        }
                    }

                    else if (seq1 == 'H')
                    {
                        cursor = 0;
                        redraw();
                    }

                    else if (seq1 == 'F')
                    {
                        cursor = buffer.size();
                        redraw();
                    }
                }

                continue;
            }

            if (static_cast<unsigned char>(c) >= 32)
            {
                buffer.insert(cursor, 1, c);
                ++cursor;
                redraw();
            }
        }
    }

    static std::vector<std::string> split_args(
        const std::string& line
    ) {
        std::vector<std::string> args;
        std::istringstream ss(line); // just googled this, im so confused what the fortnite this is
        std::string token;

        bool in_quote = false;
        char quote_char = 0; // counting quote chars

        std::string current_char;

        for (char c : line)
        {
            if (in_quote)
            {
                if (c == quote_char)
                {
                    in_quote = false;
                }

                else
                {
                    current_char += c;
                }
            }

            else if (c == '"' || c == '\'')
            {
                in_quote = true;
                quote_char = c;
            }

            else if (c == ' ' || c == '\t')
            {
                if (!current_char.empty())
                {
                    args.push_back(current_char);
                    current_char.clear();
                }
            }

            else
            {
                current_char += c;
            }
        }

        if (!current_char.empty())
        {
            args.push_back(current_char);
        }

        return args;
    }

    static void print_help() {
        std::cout <<
            "exit                                          -- exit\n"
            "help                                          -- show this help\n"
            "ls [EXTENSION-ID]                             -- list extensions or secrets\n"
            "keys <EXTENSION-ID>                           -- list keys for extension\n"
            "search <QUERY>                                -- search extensions and keys\n"
            "exists <EXTENSION-ID> <KEY>                   -- check if secret exists\n"
            "rm <EXTENSION-ID> <KEY>                       -- remove a secret\n"
            "get <EXTENSION-ID> <KEY>                      -- get a secret value\n"
            "set <EXTENSION-ID> <KEY> <VALUE>              -- set a secret value\n"
            "copy <SRC-EXT> <SRC-KEY> <DST-EXT> <DST-KEY>  -- copy a secret\n"
            "move <SRC-EXT> <SRC-KEY> <DST-EXT> <DST-KEY>  -- move a secret\n"
            "clear <EXTENSION-ID>                          -- remove all secrets for extension\n";
    }

    void run_repl(
        Database& database,
        bool json_mode,
        bool quiet
    ) {
        if (!quiet)
        {
            std::cout << "VSKS REPL, type 'help' for commands, 'exit' to quit.\n";
        }

        std::vector<std::string> history;
        std::string prompt = quiet ? "" : "VSKS >> ";
        std::string line;

        while (true)
        {
            if (!read_line(prompt, history, line))
            {
                break;
            }

            auto args = split_args(line);
            if (args.empty())
            {
                continue;
            }

            if (history.empty() || history.back() != line)
            {
                history.push_back(line);
            }

            const auto& cmd = args[0];
            if (cmd == "exit" || cmd == "quit")
            {
                break;
            }
            
            else if (cmd == "help")
            {
                print_help();
            }

            else if (cmd == "ls")
            {
                if (args.size() >= 2)
                {
                    auto secrets = database.list_secrets(args[1]);
                    print_secrets(secrets, json_mode);
                }

                else
                {
                    auto extensions = database.list_extensions();
                    print_list(extensions, json_mode);
                }
            }

            else if (cmd == "keys")
            {
                if (args.size() < 2)
                {
                    std::cerr << "Usage: keys <EXTENSION-ID>\n";
                    continue;
                }

                print_list(database.list_keys(args[1]), json_mode);
            }

            else if (cmd == "search")
            {
                if (args.size() < 2)
                {
                    std::cerr << "Usage: search <QUERY>\n";
                    continue;
                }

                print_secrets(database.search(args[1]), json_mode);
            }

            else if (cmd == "exists")
            {
                if (args.size() < 3)
                {
                    std::cerr << "Usage: exists <EXTENSION-ID> <KEY>\n";
                    continue;
                }

                bool extension = database.exists(args[1], args[2]);

                if (json_mode)
                {
                    std::cout << (extension ? "true" : "false") << "\n";
                }

                else
                {
                    std::cout << (extension ? "exists" : "not found") << "\n";
                }
            }

            else if (cmd == "get")
            {
                if (args.size() < 3)
                {
                    std::cerr << "Usage: get <EXTENSION-ID> <KEY>\n";
                    continue;
                }

                auto value = database.get(args[1], args[2]);
                if (value)
                {
                    print_value(*value, json_mode);
                }

                else
                {
                    std::cerr << "not found\n";
                }
            }

            else if (cmd == "set")
            {
                if (args.size() < 4)
                {
                    std::cerr << "Usage: set <EXTENSION-ID> <KEY> <VALUE>\n";
                    continue;
                }

                database.set(args[1], args[2], args[3]);

                if (!quiet)
                {
                    std::cout << "ok, set\n";
                }
            }

            else if (cmd == "rm")
            {
                if (args.size() < 3)
                {
                    std::cerr << "Usage: rm <EXTENSION-ID> <KEY>\n";
                    continue;
                }

                bool ok = database.remove(args[1], args[2]);

                if (!quiet)
                {
                    std::cout << (ok ? "removed" : "not found") << "\n";
                }
            }

            else if (cmd == "copy")
            {
                if (args.size() < 5)
                {
                    std::cerr << "Usage: copy <SE> <SK> <DE> <DK>\n";
                    continue;
                }

                bool ok = database.copy(args[1], args[2], args[3], args[4]);

                if (!quiet)
                {
                    std::cout << (ok ? "copied" : "source not found");
                }
            }

            else if (cmd == "move")
            {
                if (args.size() < 5)
                {
                    std::cerr << "Usage: move <SE> <SK> <DE> <DK>\n";
                    continue;
                }

                bool ok = database.move(args[1], args[2], args[3], args[4]);

                if (!quiet)
                {
                    std::cout << (ok ? "moved" : "source not found");
                }
            }

            else if (cmd == "clear")
            {
                if (args.size() < 2)
                {
                    std::cerr << "Usage: clear <EXTENSION-ID>\n";
                    continue;
                }

                int amt = database.clear(args[1]);
                if (!quiet)
                {
                    std::cout << "removed " << amt << "secret(s)\n";
                }
            }

            else
            {
                std::cerr << "unknown command: " << cmd << " (try 'help')\n";
            }
        }
    }
}
