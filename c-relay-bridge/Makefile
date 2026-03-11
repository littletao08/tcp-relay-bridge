include $(TOPDIR)/rules.mk

PKG_NAME    := tcp-relay-bridge
PKG_VERSION := 1.0.0
PKG_RELEASE := 1
PKG_LICENSE := MIT

PKG_BUILD_DIR := $(BUILD_DIR)/$(PKG_NAME)-$(PKG_VERSION)

include $(INCLUDE_DIR)/package.mk

define Package/tcp-relay-bridge
  SECTION  := net
  CATEGORY := Network
  TITLE    := TCP multi-channel relay bridge daemon (C)
  URL      := https://github.com/yourname/tcp-relay-bridge
  DEPENDS  := +libpthread +libcjson
endef

define Package/tcp-relay-bridge/description
  Lightweight TCP relay bridge daemon written in C.
  Multi-channel frame multiplexing with topic-based routing,
  token auth, automatic bridge reconnection, and procd integration.
  Protocol-compatible with the Go reference implementation.
endef

define Package/tcp-relay-bridge/conffiles
/etc/tcp-relay-bridge/config.json
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	$(CP) ./src/. $(PKG_BUILD_DIR)/
endef

define Build/Compile
	$(MAKE) -C $(PKG_BUILD_DIR) \
		CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS) -Wall -O2 -std=c11 -D_GNU_SOURCE" \
		LDFLAGS="$(TARGET_LDFLAGS) -lpthread -lcjson"
endef

define Package/tcp-relay-bridge/install
	$(INSTALL_DIR) $(1)/usr/bin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/tcp-relay-bridge \
		$(1)/usr/bin/tcp-relay-bridge

	$(INSTALL_DIR) $(1)/etc/init.d
	$(INSTALL_BIN) ./files/tcp-relay-bridge.init \
		$(1)/etc/init.d/tcp-relay-bridge

	$(INSTALL_DIR) $(1)/etc/tcp-relay-bridge
	$(INSTALL_CONF) ./files/config.json \
		$(1)/etc/tcp-relay-bridge/config.json
endef

$(eval $(call BuildPackage,tcp-relay-bridge))
