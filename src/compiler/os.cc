/*
 * exBASIC - BASIC compiler for the Atari 8-bit computers
 * Copyright (C) 2017-2025 Daniel Serpell
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program.  If not, see <http://www.gnu.org/licenses/>
 */

// os.cc: Host OS functions
#include "os.h"
#include <cstdio>
#include <memory>
#include <sys/stat.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#define HAVE_DRIVE 1
static const char *path_sep = "\\/";
#else
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#define HAVE_DRIVE 0
static const char *path_sep = "/";
#endif

static std::vector<std::string> compiler_search_path;

bool os::path_absolute(const std::string &path)
{
    if(path.find_first_of(path_sep) == 0)
        return true;
    // On windows, detect if we have a drive letter
    else if(HAVE_DRIVE && path.size() > 2 && path[1] == ':')
        return true;
    else
        return false;
}

std::string os::absolute_path(const std::string &path)
{
#ifdef _WIN32
    char buffer[MAX_PATH];
    auto length = GetFullPathNameA(path.c_str(), MAX_PATH, buffer, nullptr);
    return length && length < MAX_PATH ? std::string(buffer, length) : path;
#else
    char *resolved = realpath(path.c_str(), nullptr);
    if(!resolved)
        return path;
    std::string result(resolved);
    free(resolved);
    return result;
#endif
}

std::string os::full_path(const std::string &path, const std::string &filename)
{
    // Join a path with a filename
    if(path.empty())
        return std::string(".") + path_sep[0] + filename;
    auto pos = path.find_last_of(path_sep);
    if(pos == path.npos || (pos + 1) < path.size())
        return path + path_sep[0] + filename;
    else
        return path + filename;
}

std::string os::file_name(const std::string &path)
{
    auto p = path.find_last_of(path_sep);
    if(p != path.npos)
        return path.substr(p);
    else if(HAVE_DRIVE && path.size() > 2 && path[1] == ':')
        return path.substr(2);
    else
        return path;
}

std::string os::dir_name(const std::string &path)
{
    auto p = path.find_last_of(path_sep);
    if(p && p != path.npos)
        return path.substr(0, p);
    else if(!p && path.size())
        return path.substr(0, 1);
    else if(HAVE_DRIVE && path.size() > 2 && path[1] == ':')
        return path.substr(0, 2);
    else
        return ".";
}

// Position of the dot of the extension of a file, not of its folders
static size_t extension_pos(const std::string &name)
{
    auto sep = name.find_last_of(path_sep);
    size_t start = sep == name.npos ? 0 : sep + 1;
    auto pos = name.find_last_of('.');
    return pos == name.npos || pos <= start ? name.npos : pos;
}

std::string os::add_extension(std::string name, std::string ext)
{
    auto pos = extension_pos(name);
    if(pos == name.npos)
        return name + ext;
    else
        return name.substr(0, pos) + ext;
}

std::string os::get_extension_lower(std::string name)
{
    auto pos = extension_pos(name);
    if(pos == name.npos)
        return std::string();
    auto ret = name.substr(pos + 1);
    for(auto &c: ret)
        c = std::tolower(c);
    return ret;
}

void os::init(const std::string &prog)
{
#ifdef _WIN32
    // On windows, we need to set console output to UTF-8:
    SetConsoleOutputCP(CP_UTF8);
#else
    // No init needed.
#endif
    // Initialize the compiler search path:
    // The EXBASIC_HOME environment variable:
    const char *env = getenv("EXBASIC_HOME");
    if(env)
        compiler_search_path.emplace_back(env);
    // The directory of the invoked program
    compiler_search_path.emplace_back(dir_name(prog));
    // And on Linux systems, the instalation path
#ifndef _WIN32
    compiler_search_path.emplace_back("/usr/local/share/exbasic");
    compiler_search_path.emplace_back("/usr/share/exbasic");
#endif
}

std::string os::search_path(const std::vector<std::string> &paths,
                            const std::string &filename)
{
    // Check each possible path:
    for(auto &path : paths)
    {
        struct stat st;
        auto f = full_path(path, filename);
        auto e = stat(f.c_str(), &st);
        if(0 == e)
            return f;
    }
    // Not found, return only file name
    return filename;
}

std::string os::compiler_path(const std::string &filename)
{
    return search_path(compiler_search_path, filename);
}

std::vector<std::string> os::get_search_path(const std::string &filename)
{
    if(filename.empty())
        return compiler_search_path;
    std::vector<std::string> ret;
    for(auto &path : compiler_search_path)
        ret.emplace_back(full_path(path, filename));
    return ret;
}

int os::prog_exec(std::string exe, std::vector<std::string> &args,
                  const std::string &capture_file)
{
    std::vector<const char *> pargs;
#ifdef _WIN32
    auto exe_path = os::compiler_path(exe + ".exe");
    // Quote the arguments as the C library of the programs reads them
    std::vector<std::string> esc_args;
    for(const auto &s : args)
    {
        if(!s.empty() && s.find_first_of(" \t\"") == s.npos)
        {
            esc_args.push_back(s);
            continue;
        }
        std::string quoted = "\"";
        size_t slashes = 0;
        for(char c : s)
        {
            // Backslashes are only special before a quote
            if(c == '"')
                quoted.append(slashes + 1, '\\');
            slashes = c == '\\' ? slashes + 1 : 0;
            quoted += c;
        }
        quoted.append(slashes, '\\');
        esc_args.push_back(quoted + "\"");
    }
    // Create a vector with C pointers
    for(const auto &s : esc_args)
        pargs.push_back(s.c_str());
    pargs.push_back(nullptr);
    int saved_out = -1, saved_err = -1, capture = -1;
    if(!capture_file.empty())
    {
        fflush(stdout);
        fflush(stderr);
        capture = _open(capture_file.c_str(), _O_CREAT | _O_TRUNC | _O_WRONLY | _O_BINARY,
                        _S_IREAD | _S_IWRITE);
        if(capture < 0)
            return -1;
        saved_out = _dup(_fileno(stdout));
        saved_err = _dup(_fileno(stderr));
        _dup2(capture, _fileno(stdout));
        _dup2(capture, _fileno(stderr));
    }
    // win32 has the "spawn" function that calls the program and waits.
    int status = _spawnv(_P_WAIT, exe_path.c_str(), (char **)pargs.data());
    if(capture >= 0)
    {
        fflush(stdout);
        fflush(stderr);
        _dup2(saved_out, _fileno(stdout));
        _dup2(saved_err, _fileno(stderr));
        _close(saved_out);
        _close(saved_err);
        _close(capture);
    }
    return status;
#else
    auto exe_path = os::compiler_path(exe);
    // Create a vector with C pointers
    for(const auto &s : args)
        pargs.push_back(s.c_str());
    pargs.push_back(nullptr);

    // We reimplement "system" to allow passing arguments without escaping:

    // Ignore INT and QUIT signals in the parent process:
    sigset_t oldmask, newmask;
    struct sigaction sa = {{SIG_IGN}, 0}, oldint, oldquit;
    sigaction(SIGINT, &sa, &oldint);
    sigaction(SIGQUIT, &sa, &oldquit);

    // Block SIGCHLD
    sigemptyset(&newmask);
    sigaddset(&newmask, SIGCHLD);
    sigprocmask(SIG_BLOCK, &newmask, &oldmask);

    int status = -1;
    auto pid = fork();
    if(pid == 0)
    {
        // Child, reset INT, QUIT and CHLD signals to default
        struct sigaction sa = {{SIG_DFL}, 0};
        sigaction(SIGINT, &sa, nullptr);
        sigaction(SIGQUIT, &sa, nullptr);
        sigprocmask(SIG_SETMASK, &oldmask, nullptr);
        if(!capture_file.empty())
        {
            int fd = open(capture_file.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0600);
            if(fd < 0)
                _exit(126);
            dup2(fd, STDOUT_FILENO);
            dup2(fd, STDERR_FILENO);
            close(fd);
        }
        // Exec process
        execv(exe_path.c_str(), (char **)pargs.data());
        // If we got here, it is an error
        _exit(127);
    }
    else if(pid != -1)
    {
        // Wait until child returns
        while((waitpid(pid, &status, 0) == -1) && (errno == EINTR))
            ;
    }

    // Restore signals
    sigprocmask(SIG_SETMASK, &oldmask, NULL);
    sigaction(SIGINT, &oldint, NULL);
    sigaction(SIGQUIT, &oldquit, NULL);

    return status;
#endif
}

void os::remove_file(const std::string &path)
{
#ifdef _WIN32
    _unlink(path.c_str());
#else
    unlink(path.c_str());
#endif
}
