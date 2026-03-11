package relay

import (
	"bufio"
	"fmt"
	"os"
	"os/exec"
	"runtime"
	"strconv"
	"strings"
	"time"
)

// ============================================================
// 系统服务管理
// ============================================================

const ServiceName = "tcp-relay-bridge"

func InstallService() {
	if isOpenWrt() {
		installOpenWrtService()
	} else {
		installSystemdService()
	}
}

func UninstallService() {
	if isOpenWrt() {
		uninstallOpenWrtService()
	} else {
		uninstallSystemdService()
	}
}

func StartService() {
	if isOpenWrt() {
		exec.Command("/etc/init.d/"+ServiceName, "start").Run()
		fmt.Println("✅ OpenWrt 服务已启动")
	} else {
		exec.Command("systemctl", "start", ServiceName).Run()
		fmt.Println("✅ Systemd 服务已启动")
	}
}

func StopService() {
	if isOpenWrt() {
		exec.Command("/etc/init.d/"+ServiceName, "stop").Run()
		fmt.Println("✅ OpenWrt 服务已停止")
	} else {
		exec.Command("systemctl", "stop", ServiceName).Run()
		fmt.Println("✅ Systemd 服务已停止")
	}
}

func isOpenWrt() bool {
	_, err := os.Stat("/etc/openwrt_release")
	return err == nil
}

func installOpenWrtService() {
	exePath, _ := os.Executable()
	workDir := "/etc/" + ServiceName
	script := fmt.Sprintf(`#!/bin/sh /etc/rc.common
USE_PROCD=1
START=99
STOP=10
start_service() {
	procd_open_instance
	procd_set_param command "%s" --config "%s/config.json"
	procd_set_param cwd "%s"
	procd_set_param respawn 3600 5 0
	procd_set_param stdout 1
	procd_set_param stderr 1
	procd_close_instance
}
`, exePath, workDir, workDir)

	path := "/etc/init.d/" + ServiceName
	if err := os.WriteFile(path, []byte(script), 0755); err != nil {
		fmt.Printf("❌ 安装失败: %v (需要 root)\n", err)
		return
	}
	exec.Command("/etc/init.d/"+ServiceName, "enable").Run()
	fmt.Println("✅ OpenWrt 服务已安装")
}

func uninstallOpenWrtService() {
	exec.Command("/etc/init.d/"+ServiceName, "stop").Run()
	exec.Command("/etc/init.d/"+ServiceName, "disable").Run()
	os.Remove("/etc/init.d/" + ServiceName)
	fmt.Println("✅ OpenWrt 服务已卸载")
}

func installSystemdService() {
	exePath, _ := os.Executable()
	workDir := "/etc/" + ServiceName
	unit := fmt.Sprintf(`[Unit]
Description=TCP Relay Bridge
After=network.target

[Service]
Type=simple
WorkingDirectory=%s
ExecStart=%s --config %s/config.json
Restart=always
RestartSec=5

[Install]
WantedBy=multi-user.target
`, workDir, exePath, workDir)

	path := "/etc/systemd/system/" + ServiceName + ".service"
	if err := os.WriteFile(path, []byte(unit), 0644); err != nil {
		fmt.Printf("❌ 安装失败: %v (需要 root)\n", err)
		return
	}
	exec.Command("systemctl", "daemon-reload").Run()
	exec.Command("systemctl", "enable", ServiceName).Run()
	fmt.Println("✅ Systemd 服务已安装")
}

func uninstallSystemdService() {
	exec.Command("systemctl", "stop", ServiceName).Run()
	exec.Command("systemctl", "disable", ServiceName).Run()
	os.Remove("/etc/systemd/system/" + ServiceName + ".service")
	exec.Command("systemctl", "daemon-reload").Run()
	fmt.Println("✅ Systemd 服务已卸载")
}

// ============================================================
// 交互配置菜单
// ============================================================

var menuConfig *AppConfig
var menuConfigPath string

func RunInteractiveMenu(configPath string) {
	menuConfigPath = configPath
	var err error
	menuConfig, err = LoadConfig(configPath)
	if err != nil {
		WriteDefaultConfig(configPath)
		menuConfig, _ = LoadConfig(configPath)
	}

	reader := bufio.NewReader(os.Stdin)
	for {
		clearScreen()
		fmt.Println("=== 🚀 TCP Relay Bridge 配置 ===")
		printStatus()
		fmt.Println("\n1. 🏠 本地服务器")
		fmt.Println("2. 🎯 通道映射")
		fmt.Println("3. 📥 新增 Pull 任务")
		fmt.Println("4. 📤 新增 Push 任务")
		fmt.Println("5. 🗑️  删除远程任务")
		fmt.Println("0. 💾 保存并退出")
		fmt.Print("\n👉 选择: ")

		choice, _ := reader.ReadString('\n')
		switch strings.TrimSpace(choice) {
		case "1":
			manageLocalServers(reader)
		case "2":
			manageChannelMappings(reader)
		case "3":
			addRemoteTask(reader, "pull")
		case "4":
			addRemoteTask(reader, "push")
		case "5":
			removeRemoteTask(reader)
		case "0":
			SaveConfig(menuConfigPath, menuConfig)
			fmt.Println("✅ 已保存")
			return
		}
	}
}

func printStatus() {
	fmt.Println("\n【本地服务器】")
	for i, s := range menuConfig.LocalServers {
		js := "OFF"
		if s.EnableJS {
			js = fmt.Sprintf("ON(%dMB)", s.JSMaxMem/1024/1024)
		}
		fmt.Printf("  [%d] %s port:%d JS:%s\n", i+1, s.Name, s.Port, js)
	}
	fmt.Println("\n【通道映射】")
	for i, m := range menuConfig.ChannelMappings {
		fmt.Printf("  [%d] 0x%02X %s prefix:%v\n", i+1, m.ID, m.Name, m.TopicPrefix)
	}
	fmt.Println("\n【远程任务】")
	n := 1
	for _, t := range menuConfig.RemotePulls {
		fmt.Printf("  [%d] Pull %s topics:%v\n", n, t.Url, t.Topics)
		n++
	}
	for _, t := range menuConfig.RemotePushs {
		fmt.Printf("  [%d] Push %s topics:%v\n", n, t.Url, t.Topics)
		n++
	}
	if n == 1 {
		fmt.Println("  (暂无)")
	}
}

func manageLocalServers(reader *bufio.Reader) {
	for {
		clearScreen()
		fmt.Println("=== 本地服务器 ===")
		for i, s := range menuConfig.LocalServers {
			fmt.Printf("  [%d] %s port:%d token:%s\n", i+1, s.Name, s.Port, s.AuthToken)
		}
		fmt.Println("\n1.新增 2.删除 0.返回")
		switch askInput(reader, "👉 ") {
		case "0":
			return
		case "1":
			name := askInput(reader, "名称: ")
			port, _ := strconv.Atoi(askInput(reader, "端口: "))
			token := askInput(reader, "Token (留空用默认): ")
			if token == "" {
				token = "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr"
			}
			jsStr := askInput(reader, "JetStream (y/n): ")
			enableJS := strings.ToLower(jsStr) == "y"
			var maxMem int64
			if enableJS {
				mb, _ := strconv.Atoi(askInput(reader, "最大内存(MB,默认64): "))
				if mb <= 0 {
					mb = 64
				}
				maxMem = int64(mb) * 1024 * 1024
			}
			menuConfig.LocalServers = append(menuConfig.LocalServers, LocalServer{
				Name: name, Port: port, EnableJS: enableJS,
				JSMaxMem: maxMem, AuthToken: token, Streams: []StreamConfigItem{},
			})
			fmt.Println("✅ 已添加")
			time.Sleep(time.Second)
		case "2":
			idx, _ := strconv.Atoi(askInput(reader, "删除序号: "))
			if idx > 0 && idx <= len(menuConfig.LocalServers) {
				menuConfig.LocalServers = append(menuConfig.LocalServers[:idx-1], menuConfig.LocalServers[idx:]...)
				fmt.Println("✅ 已删除")
			}
			time.Sleep(time.Second)
		}
	}
}

func manageChannelMappings(reader *bufio.Reader) {
	for {
		clearScreen()
		fmt.Println("=== 通道映射 ===")
		for i, m := range menuConfig.ChannelMappings {
			fmt.Printf("  [%d] 0x%02X %s prefix:%v\n", i+1, m.ID, m.Name, m.TopicPrefix)
		}
		fmt.Println("\n1.新增 2.删除 0.返回")
		switch askInput(reader, "👉 ") {
		case "0":
			return
		case "1":
			idStr := askInput(reader, "通道ID (十六进制如 05): ")
			id64, _ := strconv.ParseUint(idStr, 16, 8)
			id := byte(id64)
			if id == 0xFF {
				fmt.Println("⚠️  0xFF 为认证通道保留")
				time.Sleep(2 * time.Second)
				continue
			}
			name := askInput(reader, "名称: ")
			pfxStr := askInput(reader, "前缀 (逗号分隔如 video,cam): ")
			pfxs := strings.Split(pfxStr, ",")
			for i := range pfxs {
				pfxs[i] = strings.TrimSpace(pfxs[i])
			}
			menuConfig.ChannelMappings = append(menuConfig.ChannelMappings, ChannelMapping{
				ID: id, Name: name, TopicPrefix: pfxs,
			})
			fmt.Println("✅ 已添加")
			time.Sleep(time.Second)
		case "2":
			idx, _ := strconv.Atoi(askInput(reader, "删除序号: "))
			if idx > 0 && idx <= len(menuConfig.ChannelMappings) {
				menuConfig.ChannelMappings = append(menuConfig.ChannelMappings[:idx-1], menuConfig.ChannelMappings[idx:]...)
				fmt.Println("✅ 已删除")
			}
			time.Sleep(time.Second)
		}
	}
}

func addRemoteTask(reader *bufio.Reader, mode string) {
	clearScreen()
	modeStr := map[string]string{"pull": "Pull 📥", "push": "Push 📤"}[mode]
	fmt.Printf("=== 新增 %s 任务 ===\n\n", modeStr)

	url := askInput(reader, "远程地址 (如 tcp://1.2.3.4:57987): ")
	if !strings.HasPrefix(url, "tcp://") {
		url = "tcp://" + url
	}
	port, _ := strconv.Atoi(askInput(reader, "绑定本地端口: "))
	token := askInput(reader, "Token (留空用默认): ")
	if token == "" {
		token = "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr"
	}
	topicStr := askInput(reader, "主题 (逗号分隔，留空=全部): ")
	var topics []string
	if topicStr != "" {
		for _, t := range strings.Split(topicStr, ",") {
			topics = append(topics, strings.TrimSpace(t))
		}
	}

	task := RemoteTask{
		Name:          fmt.Sprintf("%s-task", mode),
		Url:           url,
		Topics:        topics,
		BindLocalPort: port,
		AuthToken:     token,
	}
	if mode == "pull" {
		menuConfig.RemotePulls = append(menuConfig.RemotePulls, task)
	} else {
		menuConfig.RemotePushs = append(menuConfig.RemotePushs, task)
	}
	fmt.Printf("✅ %s 任务已添加\n", modeStr)
	time.Sleep(time.Second)
}

func removeRemoteTask(reader *bufio.Reader) {
	clearScreen()
	fmt.Println("=== 删除远程任务 ===\n")
	n := 1
	for _, t := range menuConfig.RemotePulls {
		fmt.Printf("  [%d] Pull %s\n", n, t.Url)
		n++
	}
	for _, t := range menuConfig.RemotePushs {
		fmt.Printf("  [%d] Push %s\n", n, t.Url)
		n++
	}
	if n == 1 {
		fmt.Println("  (暂无)")
		time.Sleep(2 * time.Second)
		return
	}
	idx, _ := strconv.Atoi(askInput(reader, "删除序号 (0取消): "))
	if idx <= 0 {
		return
	}
	pullLen := len(menuConfig.RemotePulls)
	if idx <= pullLen {
		menuConfig.RemotePulls = append(menuConfig.RemotePulls[:idx-1], menuConfig.RemotePulls[idx:]...)
		fmt.Println("✅ Pull 任务已删除")
	} else {
		i := idx - pullLen - 1
		menuConfig.RemotePushs = append(menuConfig.RemotePushs[:i], menuConfig.RemotePushs[i+1:]...)
		fmt.Println("✅ Push 任务已删除")
	}
	time.Sleep(time.Second)
}

func askInput(r *bufio.Reader, prompt string) string {
	fmt.Print(prompt)
	line, _ := r.ReadString('\n')
	return strings.TrimSpace(line)
}

func clearScreen() {
	cmd := exec.Command("clear")
	if runtime.GOOS == "windows" {
		cmd = exec.Command("cmd", "/c", "cls")
	}
	cmd.Stdout = os.Stdout
	cmd.Run()
}
