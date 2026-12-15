#include "plugins.hpp"
#include "plugin_http.hpp"
#include "plugin_cookies.hpp"
#include "plugin_keyring.hpp"

#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace
{
constexpr char settings[] = "download0/plugins-v23/KinoZal.TV.settings";
unsigned requests = 0;

void set(const char *name, const char *value)
{
    std::ofstream(std::filesystem::path(settings) / name) << value;
}
}

int movian::plugins::http_request(const char *url, bool post, const Header *headers, int count,
                                  const char *payload, std::size_t length, char *, std::size_t,
                                  HttpResponse &response) noexcept
{
    ++requests;
    assert(post && !std::strcmp(url, "https://mirror.example/takelogin.php"));
    assert(count == 3 && !std::strcmp(headers[1].value, "https://mirror.example/") &&
           !std::strcmp(headers[2].value, "https://mirror.example"));
    constexpr char form[] = "username=test&password=a%26b&returnto=";
    assert(length == sizeof form - 1 && !std::memcmp(payload, form, length));
    response.status = 302;
    std::strcpy(response.headers, "Set-Cookie: uid=1; Path=/\r\nSet-Cookie: pass=fixture; Path=/\r\n");
    return 0;
}

int main()
{
    using namespace movian::plugins;
    char origin[264]{}, error[160]{};
    std::filesystem::create_directories(settings);
    assert(kinozal_login_origin(origin) && !std::strcmp(origin, "https://kinozal.cloudns.nz"));
    set("domain", "xdomainx");
    set("domainx", "mirror.example");
    set("protocol", "https://");
    assert(kinozal_login_origin(origin));
    assert(!std::strcmp(origin, "https://mirror.example"));
    assert(kinozal_login(origin, "test", "a&b", error, sizeof error) && requests == 1);
    const auto path = std::filesystem::path(settings).parent_path() / "KinoZal.TV.stores/httpcookies";
    assert((std::filesystem::status(path).permissions() & std::filesystem::perms::others_read)
           == std::filesystem::perms::none);
    CookieJar jar{};
    std::ifstream saved(path, std::ios::binary);
    assert(saved.read(reinterpret_cast<char *>(&jar), sizeof jar));
    char cookies[4096];
    jar.header("https://mirror.example/download/0", cookies, time(nullptr));
    assert(!std::strcmp(cookies, "uid=1; pass=fixture"));
    // The accepted login is kept in the keyring like Showtime's keyring file.
    const auto stores = std::filesystem::path(settings).parent_path() / "KinoZal.TV.stores";
    const auto keyring = stores / "keyring";
    assert((std::filesystem::status(keyring).permissions() & std::filesystem::perms::others_read)
           == std::filesystem::perms::none);
    Keyring key{};
    std::ifstream saved_keys(keyring, std::ios::binary);
    assert(saved_keys.read(reinterpret_cast<char *>(&key), sizeof key));
    assert(!std::strcmp(key.username, "test") && !std::strcmp(key.password, "a&b"));
    // Version 0.1.3.10 selects the full HTTPS origin, with no protocol option.
    set("domain", "https://mirror.example");
    assert(std::filesystem::remove(std::filesystem::path(settings) / "protocol"));
    assert(kinozal_login_origin(origin) && !std::strcmp(origin, "https://mirror.example"));
    // With no session cookies, restore must POST to that configured origin.
    assert(std::filesystem::remove(stores / "httpcookies"));
    assert(kinozal_restore_session("https://mirror.example/download/0") && requests == 2);
    assert((std::filesystem::status(stores / "httpcookies").permissions() & std::filesystem::perms::others_read)
           == std::filesystem::perms::none);
    // Fresh cookies suffice, so no further login request is made.
    assert(kinozal_restore_session("https://mirror.example/index.php") && requests == 2);
    set("domain", "https://mirror.example/other");
    assert(!kinozal_login_origin(origin));
    set("domain", "http://mirror.example");
    assert(!kinozal_login_origin(origin));
    set("domain", "xdomain0");
    set("domain0", "https://mirror.example");
    assert(kinozal_login_origin(origin) && !std::strcmp(origin, "https://mirror.example"));
    set("domain", "xdomainx");
    // Simulate loss of the original profile path after an early successful open.
    prepare_file_access();
    std::filesystem::rename("download0", "held-profile");
    assert(kinozal_login_origin(origin) && !std::strcmp(origin, "https://mirror.example"));
    assert(kinozal_restore_session("https://mirror.example/index.php") && requests == 2);
    std::filesystem::rename("held-profile", "download0");
    // Other origins are ignored.
    assert(!kinozal_restore_session("https://example.org/download/0") && requests == 2);
    // Without a keyring there is nothing to restore.
    assert(std::filesystem::remove(keyring));
    assert(std::filesystem::remove(stores / "httpcookies"));
    assert(!kinozal_restore_session("https://mirror.example/download/0") && requests == 2);
    set("domainx", "other.example");
    assert(!kinozal_login(origin, "test", "a&b", error, sizeof error) && requests == 2);
    set("domainx", "mirror.example@other.example");
    assert(!kinozal_login_origin(origin));
    set("protocol", "http://");
    set("domainx", "mirror.example");
    assert(!kinozal_login_origin(origin) && requests == 2);
    // After prepare_file_access, unlinking the files makes openat return
    // ENOENT. Only the startup cache can still answer domain0.
    set("protocol", "https://");
    set("domain", "xdomain0");
    set("domain0", "https://cached.example");
    set("tosaccepted", "1");
    prepare_file_access();
    const auto settings_dir = std::filesystem::path(settings);
    assert(std::filesystem::remove(settings_dir / "protocol"));
    assert(std::filesystem::remove(settings_dir / "domain"));
    assert(std::filesystem::remove(settings_dir / "domain0"));
    assert(std::filesystem::remove(settings_dir / "tosaccepted"));
    assert(kinozal_login_origin(origin) && !std::strcmp(origin, "https://cached.example"));
}
