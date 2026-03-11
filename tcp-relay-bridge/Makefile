include $(TOPDIR)/rules.mk

PKG_NAME:=tcp-relay-bridge
PKG_VERSION:=1.0.0
PKG_RELEASE:=1
PKG_LICENSE:=MIT
PKG_MAINTAINER:=Your Name <your@email.com>

PKG_BUILD_DIR:=$(BUILD_DIR)/$(PKG_NAME)-$(PKG_VERSION)
PKG_BUILD_DEPENDS:=golang/host
PKG_BUILD_PARALLEL:=1
PKG_USE_MIPS16:=0

GO_PKG:=github.com/yourname/tcp-relay-bridge
GO_PKG_BUILD_PKG:=$(GO_PKG)/cmd/tcp-relay-bridge

include $(INCLUDE_DIR)/package.mk
include $(TOPDIR)/feeds/packages/lang/golang/golang-package.mk

define Package/tcp-relay-bridge
  SECTION:=net
  CATEGORY:=Network
  TITLE:=TCP multi-channel relay bridge daemon
  URL:=https://github.com/yourname/tcp-relay-bridge
  DEPENDS:=$(GO_ARCH_DEPENDS)
endef

define Package/tcp-relay-bridge/description
  Lightweight TCP relay bridge daemon supporting multi-channel frame
  multiplexing with topic-based routing, auth tokens, and automatic
  bridge reconnection. Status is written to /tmp for LuCI monitoring.
endef

define Package/tcp-relay-bridge/conffiles
/etc/tcp-relay-bridge/config.json
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)/src
	$(CP) ./src/. $(PKG_BUILD_DIR)/src/
endef

define Build/Compile
	$(call GoPackage/Build/Compile)
endef

define Package/tcp-relay-bridge/install
	$(INSTALL_DIR) $(1)/usr/bin
	$(INSTALL_BIN) $(GO_PKG_BUILD_BIN_DIR)/tcp-relay-bridge $(1)/usr/bin/tcp-relay-bridge

	$(INSTALL_DIR) $(1)/etc/init.d
	$(INSTALL_BIN) ./files/tcp-relay-bridge.init $(1)/etc/init.d/tcp-relay-bridge

	$(INSTALL_DIR) $(1)/etc/tcp-relay-bridge
	$(INSTALL_CONF) ./files/config.json $(1)/etc/tcp-relay-bridge/config.json
endef

$(eval $(call GoBinPackage,tcp-relay-bridge))
$(eval $(call BuildPackage,tcp-relay-bridge))
