package main

import (
	"flag"
	"fmt"
	"log"
	"os"
	"time"

	relay "github.com/yourname/tcp-relay-bridge"
)

func main() {
	log.SetOutput(os.Stdout)
	log.SetFlags(log.Ltime)

	configPath  := flag.String("config",      "/etc/tcp-relay-bridge/config.json", "配置文件路径")
	statusPath  := flag.String("status-file", relay.DefaultStatusPath,              "状态输出文件路径 (供 LuCI 读取)")
	initConfig  := flag.String("init-config", "",                                   "生成默认配置到指定路径后退出")
	setupMode   := flag.Bool("setup",         false, "进入交互配置模式 (CLI)")
	install     := flag.Bool("install",       false, "安装系统服务")
	uninstall   := flag.Bool("uninstall",     false, "卸载系统服务")
	startSvc    := flag.Bool("start",         false, "启动服务")
	stopSvc     := flag.Bool("stop",          false, "停止服务")
	flag.Parse()

	if *initConfig != "" {
		if relay.FileExists(*initConfig) {
			fmt.Printf("⚠️  配置已存在，跳过: %s\n", *initConfig)
			return
		}
		if err := relay.WriteDefaultConfig(*initConfig); err != nil {
			log.Fatalf("❌ 写入默认配置失败: %v", err)
		}
		fmt.Printf("✅ 默认配置已写入: %s\n", *initConfig)
		return
	}

	switch {
	case *install:   relay.InstallService(); return
	case *uninstall: relay.UninstallService(); return
	case *startSvc:  relay.StartService(); return
	case *stopSvc:   relay.StopService(); return
	}

	if *setupMode {
		relay.RunInteractiveMenu(*configPath)
		return
	}

	if !relay.FileExists(*configPath) {
		log.Printf("⚠️  配置文件不存在，生成默认配置: %s", *configPath)
		if err := relay.WriteDefaultConfig(*configPath); err != nil {
			log.Fatalf("❌ 无法创建默认配置: %v", err)
		}
	}

	config, err := relay.LoadConfig(*configPath)
	if err != nil {
		log.Fatalf("❌ 配置文件加载失败: %v", err)
	}

	fmt.Printf("\n🚀 TCP Relay Bridge v1.0\n")
	fmt.Printf("   配置文件:     %s\n", *configPath)
	fmt.Printf("   状态文件:     %s\n", *statusPath)
	fmt.Printf("   本地服务器:   %d\n", len(config.LocalServers))
	fmt.Printf("   Pull 任务:    %d\n", len(config.RemotePulls))
	fmt.Printf("   Push 任务:    %d\n", len(config.RemotePushs))
	fmt.Printf("   通道映射:     %d\n\n", len(config.ChannelMappings))

	server := relay.NewRelayServer(config)

	// 启动状态文件写入 (供 LuCI 实时监控)
	server.StartStatusWriter(*statusPath, 5*time.Second)

	if err := server.Run(); err != nil {
		log.Fatalf("❌ Server error: %v", err)
	}
}
