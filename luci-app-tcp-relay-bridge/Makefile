include $(TOPDIR)/rules.mk
include $(INCLUDE_DIR)/package.mk

PKG_NAME:=luci-app-tcp-relay-bridge
PKG_VERSION:=1.0.0
PKG_RELEASE:=1
PKG_LICENSE:=MIT
PKG_ARCH:=all

define Package/luci-app-tcp-relay-bridge
  SECTION:=luci
  CATEGORY:=LuCI
  SUBMENU:=3. Applications
  TITLE:=LuCI support for TCP Relay Bridge
  DEPENDS:=+luci-base +tcp-relay-bridge
  PKGARCH:=all
endef

define Package/luci-app-tcp-relay-bridge/description
  LuCI web interface for TCP Relay Bridge.
  Provides real-time status monitoring and full configuration management
  (local servers, JetStream streams, channel mappings, pull/push tasks).
endef

define Build/Compile
endef

define Package/luci-app-tcp-relay-bridge/install
	# Lua controller
	$(INSTALL_DIR) $(1)/usr/lib/lua/luci/controller
	$(INSTALL_DATA) ./luasrc/controller/tcp_relay_bridge.lua \
		$(1)/usr/lib/lua/luci/controller/tcp_relay_bridge.lua

	# JS view files
	$(INSTALL_DIR) $(1)/www/luci-static/resources/view/tcp-relay-bridge
	$(INSTALL_DATA) ./htdocs/luci-static/resources/view/tcp-relay-bridge/overview.js \
		$(1)/www/luci-static/resources/view/tcp-relay-bridge/overview.js
	$(INSTALL_DATA) ./htdocs/luci-static/resources/view/tcp-relay-bridge/servers.js \
		$(1)/www/luci-static/resources/view/tcp-relay-bridge/servers.js
	$(INSTALL_DATA) ./htdocs/luci-static/resources/view/tcp-relay-bridge/channels.js \
		$(1)/www/luci-static/resources/view/tcp-relay-bridge/channels.js
	$(INSTALL_DATA) ./htdocs/luci-static/resources/view/tcp-relay-bridge/remote.js \
		$(1)/www/luci-static/resources/view/tcp-relay-bridge/remote.js

	# Clear LuCI cache on install
	$(INSTALL_DIR) $(1)/etc/uci-defaults
	$(INSTALL_BIN) ./files/luci-app-tcp-relay-bridge.defaults \
		$(1)/etc/uci-defaults/luci-app-tcp-relay-bridge
endef

$(eval $(call BuildPackage,luci-app-tcp-relay-bridge))
