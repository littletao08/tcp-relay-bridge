package relay

import (
	"encoding/json"
	"fmt"
	"log"
	"os"
	"time"
)

const DefaultStatusPath = "/tmp/tcp-relay-bridge.status.json"

// ChannelStat represents per-channel frame counters for status reporting.
type ChannelStat struct {
	Name    string `json:"name"`
	ID      string `json:"id"`
	RX      uint64 `json:"rx"`
	TX      uint64 `json:"tx"`
	Dropped uint64 `json:"dropped"`
}

// ClientInfo represents a connected peer in the status report.
type ClientInfo struct {
	Addr     string   `json:"addr"`
	IsBridge bool     `json:"is_bridge"`
	Name     string   `json:"name,omitempty"`
	Channels []string `json:"channels"`
}

// StatusReport is the full snapshot written to the status file.
type StatusReport struct {
	Clients       int           `json:"clients"`
	Bridges       int           `json:"bridges"`
	UptimeSeconds int64         `json:"uptime_seconds"`
	Channels      []ChannelStat `json:"channels"`
	ClientList    []ClientInfo  `json:"client_list"`
}

// buildReport snapshots the current state of the relay server.
func (s *RelayServer) buildReport(startTime time.Time) StatusReport {
	s.stats.mu.RLock()
	clients := s.stats.clientsCount
	bridges := s.stats.bridgesCount

	var chanStats []ChannelStat
	if len(s.config.ChannelMappings) > 0 {
		for _, m := range s.config.ChannelMappings {
			chanStats = append(chanStats, ChannelStat{
				Name:    m.Name,
				ID:      fmt.Sprintf("0x%02X", m.ID),
				RX:      s.stats.rxFrames[m.ID],
				TX:      s.stats.txFrames[m.ID],
				Dropped: s.stats.droppedFrames[m.ID],
			})
		}
	} else {
		defaults := []struct {
			id   byte
			name string
		}{
			{ChannelVideo, "视频流"}, {ChannelAudio, "音频流"},
			{ChannelCmd, "命令"}, {ChannelResult, "结果"},
		}
		for _, d := range defaults {
			chanStats = append(chanStats, ChannelStat{
				Name:    d.name,
				ID:      fmt.Sprintf("0x%02X", d.id),
				RX:      s.stats.rxFrames[d.id],
				TX:      s.stats.txFrames[d.id],
				Dropped: s.stats.droppedFrames[d.id],
			})
		}
	}
	s.stats.mu.RUnlock()

	s.clientsLock.RLock()
	var clientList []ClientInfo
	for c := range s.clients {
		info := ClientInfo{
			Addr:     c.addr,
			IsBridge: c.isBridge,
			Name:     c.bridgeName,
		}
		s.subsLock.RLock()
		for ch := range s.subscribers {
			if s.subscribers[ch][c] {
				info.Channels = append(info.Channels, fmt.Sprintf("0x%02X", ch))
			}
		}
		s.subsLock.RUnlock()
		clientList = append(clientList, info)
	}
	s.clientsLock.RUnlock()

	return StatusReport{
		Clients:       clients,
		Bridges:       bridges,
		UptimeSeconds: int64(time.Since(startTime).Seconds()),
		Channels:      chanStats,
		ClientList:    clientList,
	}
}

// StartStatusWriter periodically writes a status JSON snapshot to path.
// This file is read by the LuCI app for real-time monitoring.
func (s *RelayServer) StartStatusWriter(path string, interval time.Duration) {
	startTime := time.Now()
	go func() {
		ticker := time.NewTicker(interval)
		defer ticker.Stop()

		writeStatus := func() {
			report := s.buildReport(startTime)
			data, err := json.Marshal(report)
			if err != nil {
				return
			}
			if err := os.WriteFile(path, data, 0644); err != nil {
				log.Printf("⚠️  [Status] 写入状态文件失败: %v", err)
			}
		}

		// Write immediately on start
		writeStatus()
		for range ticker.C {
			writeStatus()
		}
	}()
}
