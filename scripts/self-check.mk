# SPDX-License-Identifier: GPL-3.0-or-later
# Fresh output directory per invocation. Separate translation units let
# ccache share work across tests without sharing objects built with other flags.
.PHONY: all
all:
.DELETE_ON_ERROR:
common := -Wall -Wextra -Werror -Iapp/src
host := -DMOVIAN_HOST_PREVIEW
torrent := $(host) -pthread -DMOVIAN_TORRENT_TEST -DMOVIAN_TORRENT_TEST_TRACKER -DMOVIAN_TORRENT_DHT
crypto := -l:libcrypto.so.3
ifneq ($(USE_CCACHE),0)
cache := $(shell command -v ccache)
endif

# program(name, cpp sources, compile/link flags, libraries)
define program
all: $(out)/$(1)
$(out)/$(1): $(addprefix $(out)/$(1).obj/,$(2:.cpp=.o))
	@$(CXX) $(3) $$^ $(4) -o $$@
$(out)/$(1).obj/%.o: %.cpp
	@mkdir -p $$(@D)
	@$(cache) $(CXX) -std=c++20 $(common) $(3) -c $$< -o $$@
endef

$(eval $(call program,listener-ports,tests/listener_ports.cpp app/src/network.cpp app/src/network_ftp_server.cpp app/src/fs.cpp app/src/diagnostics.cpp,$(host) -pthread))
$(eval $(call program,network-discovery,tests/network_discovery.cpp app/src/network_discovery.cpp app/src/network.cpp app/src/network_ftp_server.cpp app/src/fs.cpp app/src/diagnostics.cpp,$(host) -DMOVIAN_DISCOVERY_TEST -pthread))
$(eval $(call program,plugin-uninstall,tests/plugin_uninstall.cpp,$(host)))
$(eval $(call program,cookie-bridge,tests/plugin_cookie_bridge.cpp,$(host) -pthread))
$(eval $(call program,profile-reset,app/src/profile_reset.cpp app/src/title_access_io.cpp app/src/fs.cpp tests/profile_reset.cpp,$(host)))
$(eval $(call program,stpp-server,tests/stpp_server.cpp app/src/stpp.cpp,-pthread -DMOVIAN_STPP_TEST,$(crypto)))
$(eval $(call program,input-file,tests/input_file.cpp,-DMOVIAN_HAVE_SMB2))
$(eval $(call program,plugin-http-native,app/src/plugin_http.cpp tests/plugin_http_native.cpp,-pthread))
$(eval $(call program,plugin-media,app/src/plugin_media.cpp app/src/plugin_http.cpp tests/plugin_media.cpp,$(host)))
$(eval $(call program,diagnostics,app/src/diagnostics.cpp tests/diagnostics.cpp,$(host) -pthread))
$(eval $(call program,settings-clock,app/src/settings.cpp tests/settings_clock.cpp,$(host)))
$(eval $(call program,audio-pacing,app/src/audio.cpp app/src/diagnostics.cpp tests/audio_pacing.cpp,$(host) -DMOVIAN_AUDIO_TEST -pthread))
$(eval $(call program,settings-seek,app/src/settings.cpp tests/settings_seek.cpp,$(host)))
$(eval $(call program,settings-video,app/src/settings.cpp tests/settings_video.cpp,$(host)))
$(eval $(call program,fs-sort,app/src/fs.cpp tests/fs_sort.cpp,$(host)))
$(eval $(call program,torrent-settings,app/src/settings.cpp tests/torrent_settings.cpp,$(host)))
$(eval $(call program,piece-cache,app/src/torrent_stream.cpp app/src/diagnostics.cpp tests/torrent_piece_cache.cpp,$(host) -pthread))
$(eval $(call program,multi-peer,app/src/torrent.cpp app/src/torrent_peer.cpp app/src/torrent_stream.cpp app/src/diagnostics.cpp tests/torrent_multi_peer.cpp,$(torrent),$(crypto)))

all: $(out)/network-posix
$(out)/network-posix: $(out)/network_posix.o $(out)/test_network_posix.o
	@$(CC) $^ -o $@
$(out)/network_posix.o: app/src/network_posix.c
$(out)/test_network_posix.o: tests/network_posix.c
$(out)/network_posix.o $(out)/test_network_posix.o:
	@$(cache) $(CC) -std=c11 -D_POSIX_C_SOURCE=200112L $(common) -DMOVIAN_NETWORK_POSIX_TEST -c $< -o $@
