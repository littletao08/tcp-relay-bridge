// Package relay provides TCP multi-channel relay bridge functionality.
package relay

import (
	"encoding/binary"
	"encoding/json"
	"fmt"
	"os"
	"strings"
	"sync"
	"time"
)

// ============================================================
// 配置结构
// ============================================================

type ChannelMapping struct {
	ID          byte     `json:"id"`
	Name        string   `json:"name"`
	TopicPrefix []string `json:"topic_prefix"`
}

type StreamConfigItem struct {
	Name     string   `json:"name"`
	Subjects []string `json:"subjects"`
	MaxBytes int64    `json:"max_bytes"`
}

type LocalServer struct {
	Name      string             `json:"name"`
	Port      int                `json:"port"`
	EnableJS  bool               `json:"enable_js"`
	JSMaxMem  int64              `json:"js_max_mem"`
	AuthToken string             `json:"auth_token"`
	Streams   []StreamConfigItem `json:"streams"`
}

type RemoteTask struct {
	Name          string   `json:"name"`
	Url           string   `json:"url"`
	Topics        []string `json:"topics"`
	BindLocalPort int      `json:"bind_local_port"`
	UseRemoteJS   bool     `json:"use_remote_js"`
	AuthToken     string   `json:"auth_token"`
}

type AppConfig struct {
	LocalServers    []LocalServer    `json:"local_servers"`
	RemotePulls     []RemoteTask     `json:"remote_pulls"`
	RemotePushs     []RemoteTask     `json:"remote_pushs"`
	GlobalTopics    []string         `json:"global_topics"`
	ChannelMappings []ChannelMapping `json:"channel_mappings"`
}

func LoadConfig(path string) (*AppConfig, error) {
	data, err := os.ReadFile(path)
	if err != nil {
		return nil, err
	}
	var config AppConfig
	if err := json.Unmarshal(data, &config); err != nil {
		return nil, err
	}
	return &config, nil
}

func SaveConfig(path string, config *AppConfig) error {
	data, err := json.MarshalIndent(config, "", "  ")
	if err != nil {
		return err
	}
	return os.WriteFile(path, data, 0644)
}

func WriteDefaultConfig(path string) error {
	cfg := defaultConfig()
	return SaveConfig(path, cfg)
}

func FileExists(path string) bool {
	info, err := os.Stat(path)
	return err == nil && !info.IsDir()
}

func defaultConfig() *AppConfig {
	return &AppConfig{
		LocalServers: []LocalServer{
			{
				Name:      "指令通道",
				Port:      57986,
				EnableJS:  false,
				JSMaxMem:  0,
				AuthToken: "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr",
				Streams:   []StreamConfigItem{},
			},
			{
				Name:      "音视频流通道",
				Port:      57987,
				EnableJS:  true,
				JSMaxMem:  128 * 1024 * 1024,
				AuthToken: "Xy7z9A2b3C4d5E6fG7h8I9j0KlMnOpQr",
				Streams: []StreamConfigItem{
					{Name: "STREAM-VIDEO", Subjects: []string{"cam.>"}, MaxBytes: 96 * 1024 * 1024},
					{Name: "STREAM-AUDIO", Subjects: []string{"audio.>"}, MaxBytes: 16 * 1024 * 1024},
				},
			},
		},
		RemotePulls: []RemoteTask{},
		RemotePushs: []RemoteTask{},
		ChannelMappings: []ChannelMapping{
			{ID: 0x01, Name: "视频流", TopicPrefix: []string{"video", "cam"}},
			{ID: 0x02, Name: "音频流", TopicPrefix: []string{"audio", "mic"}},
			{ID: 0x03, Name: "命令", TopicPrefix: []string{"cmd", "control"}},
			{ID: 0x04, Name: "结果", TopicPrefix: []string{"result", "response"}},
		},
	}
}

// ============================================================
// 协议常量与帧
// ============================================================

const (
	ChannelAuth   = 0xFF
	ChannelVideo  = 0x01
	ChannelAudio  = 0x02
	ChannelCmd    = 0x03
	ChannelResult = 0x04

	SendBufferSize = 2 * 1024 * 1024
	MaxFrameSize   = 10 * 1024 * 1024
	MaxTopicLength = 255
	AuthTimeout    = 10 * time.Second
)

// 帧格式: [1B channel][4B totalLen][1B topicLen][NB topic][MB payload]
type Frame struct {
	Channel byte
	Topic   string
	Data    []byte
}

func (f *Frame) Marshal() []byte {
	topicBytes := []byte(f.Topic)
	if len(topicBytes) > MaxTopicLength {
		topicBytes = topicBytes[:MaxTopicLength]
	}
	topicLen := len(topicBytes)
	totalLen := 1 + topicLen + len(f.Data)
	frame := make([]byte, 5+totalLen)
	frame[0] = f.Channel
	binary.BigEndian.PutUint32(frame[1:5], uint32(totalLen))
	frame[5] = byte(topicLen)
	copy(frame[6:], topicBytes)
	copy(frame[6+topicLen:], f.Data)
	return frame
}

func UnmarshalFrame(header []byte, data []byte) (*Frame, error) {
	if len(data) < 1 {
		return &Frame{Channel: header[0]}, nil
	}
	topicLen := int(data[0])
	if topicLen > len(data)-1 {
		return nil, fmt.Errorf("invalid topic length: %d", topicLen)
	}
	topic := ""
	payload := data[1:]
	if topicLen > 0 {
		topic = string(data[1 : 1+topicLen])
		payload = data[1+topicLen:]
	}
	return &Frame{Channel: header[0], Topic: topic, Data: payload}, nil
}

// ============================================================
// 统计
// ============================================================

type Stats struct {
	mu            sync.RWMutex
	rxFrames      map[byte]uint64
	txFrames      map[byte]uint64
	droppedFrames map[byte]uint64
	clientsCount  int
	bridgesCount  int
}

func NewStats() *Stats {
	return &Stats{
		rxFrames:      make(map[byte]uint64),
		txFrames:      make(map[byte]uint64),
		droppedFrames: make(map[byte]uint64),
	}
}

func (s *Stats) IncrementRx(ch byte)      { s.mu.Lock(); s.rxFrames[ch]++; s.mu.Unlock() }
func (s *Stats) IncrementTx(ch byte)      { s.mu.Lock(); s.txFrames[ch]++; s.mu.Unlock() }
func (s *Stats) IncrementDropped(ch byte) { s.mu.Lock(); s.droppedFrames[ch]++; s.mu.Unlock() }
func (s *Stats) SetClients(n int)         { s.mu.Lock(); s.clientsCount = n; s.mu.Unlock() }
func (s *Stats) SetBridges(n int)         { s.mu.Lock(); s.bridgesCount = n; s.mu.Unlock() }

func (s *Stats) Report() {
	s.mu.RLock()
	defer s.mu.RUnlock()
	fmt.Printf("\n📊 [Stats] Clients:%d Bridges:%d\n", s.clientsCount, s.bridgesCount)
	fmt.Printf("   RX Video=%d Audio=%d Cmd=%d Result=%d\n",
		s.rxFrames[ChannelVideo], s.rxFrames[ChannelAudio],
		s.rxFrames[ChannelCmd], s.rxFrames[ChannelResult])
	fmt.Printf("   TX Video=%d Audio=%d Cmd=%d Result=%d\n",
		s.txFrames[ChannelVideo], s.txFrames[ChannelAudio],
		s.txFrames[ChannelCmd], s.txFrames[ChannelResult])
	total := uint64(0)
	for _, v := range s.droppedFrames {
		total += v
	}
	if total > 0 {
		fmt.Printf("   ⚠️  Dropped: %d\n", total)
	}
}

// ============================================================
// 主题匹配
// ============================================================

func matchTopicPattern(topic, pattern string) bool {
	if pattern == ">" {
		return true
	}
	if strings.HasSuffix(pattern, ".>") {
		return strings.HasPrefix(topic, pattern[:len(pattern)-2])
	}
	return topic == pattern
}
