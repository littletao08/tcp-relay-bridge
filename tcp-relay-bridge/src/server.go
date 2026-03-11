package relay

import (
	"encoding/binary"
	"fmt"
	"io"
	"log"
	"net"
	"strings"
	"sync"
	"time"
)

// ============================================================
// 客户端
// ============================================================

type Client struct {
	conn          net.Conn
	addr          string
	authenticated bool
	subscriptions map[byte]bool
	topicFilters  map[byte][]string
	sendChan      chan []byte
	closeChan     chan struct{}
	closeOnce     sync.Once
	isBridge      bool
	bridgeName    string
}

func NewClient(conn net.Conn) *Client {
	return &Client{
		conn:          conn,
		addr:          conn.RemoteAddr().String(),
		subscriptions: make(map[byte]bool),
		topicFilters:  make(map[byte][]string),
		sendChan:      make(chan []byte, 1000),
		closeChan:     make(chan struct{}),
	}
}

func (c *Client) Close() {
	c.closeOnce.Do(func() {
		close(c.closeChan)
		c.conn.Close()
	})
}

func (c *Client) matchesTopic(channel byte, topic string) bool {
	filters, ok := c.topicFilters[channel]
	if !ok || len(filters) == 0 {
		return true
	}
	for _, f := range filters {
		if matchTopicPattern(topic, f) {
			return true
		}
	}
	return false
}

// ============================================================
// 中继服务器
// ============================================================

type RelayServer struct {
	config      *AppConfig
	stats       *Stats
	clients     map[*Client]bool
	clientsLock sync.RWMutex
	subscribers map[byte]map[*Client]bool
	subsLock    sync.RWMutex
}

func NewRelayServer(config *AppConfig) *RelayServer {
	return &RelayServer{
		config:      config,
		stats:       NewStats(),
		clients:     make(map[*Client]bool),
		subscribers: make(map[byte]map[*Client]bool),
	}
}

func (s *RelayServer) addClient(c *Client) {
	s.clientsLock.Lock()
	defer s.clientsLock.Unlock()
	s.clients[c] = true
	s.updateCounts()
}

func (s *RelayServer) removeClient(c *Client) {
	s.clientsLock.Lock()
	delete(s.clients, c)
	s.clientsLock.Unlock()

	s.subsLock.Lock()
	for ch := range s.subscribers {
		delete(s.subscribers[ch], c)
	}
	s.subsLock.Unlock()

	s.clientsLock.RLock()
	s.updateCounts()
	s.clientsLock.RUnlock()
}

// caller must hold clientsLock
func (s *RelayServer) updateCounts() {
	clients, bridges := 0, 0
	for c := range s.clients {
		if c.isBridge {
			bridges++
		} else {
			clients++
		}
	}
	s.stats.SetClients(clients)
	s.stats.SetBridges(bridges)
}

func (s *RelayServer) subscribe(c *Client, channel byte, topics []string) {
	s.subsLock.Lock()
	defer s.subsLock.Unlock()
	if s.subscribers[channel] == nil {
		s.subscribers[channel] = make(map[*Client]bool)
	}
	s.subscribers[channel][c] = true
	c.subscriptions[channel] = true
	if len(topics) > 0 {
		c.topicFilters[channel] = topics
	}

	prefix := "Client"
	topicInfo := "all"
	if c.isBridge {
		prefix = fmt.Sprintf("Bridge[%s]", c.bridgeName)
	}
	if len(topics) > 0 {
		topicInfo = strings.Join(topics, ",")
	}
	log.Printf("📡 [Subscribe] %s %s -> ch 0x%02X (topics: %s)", prefix, c.addr, channel, topicInfo)
}

func (s *RelayServer) broadcast(frame *Frame, sender *Client) {
	s.subsLock.RLock()
	subs := s.subscribers[frame.Channel]
	if len(subs) == 0 {
		s.subsLock.RUnlock()
		return
	}
	list := make([]*Client, 0, len(subs))
	for c := range subs {
		list = append(list, c)
	}
	s.subsLock.RUnlock()

	data := frame.Marshal()
	for _, c := range list {
		if c == sender {
			continue
		}
		if !c.matchesTopic(frame.Channel, frame.Topic) {
			continue
		}
		select {
		case c.sendChan <- data:
			s.stats.IncrementTx(frame.Channel)
		default:
			s.stats.IncrementDropped(frame.Channel)
		}
	}
}

// ── 认证 ──────────────────────────────────────────────────

func (s *RelayServer) authenticate(c *Client, expected string) bool {
	header := make([]byte, 5)
	if _, err := io.ReadFull(c.conn, header); err != nil {
		return false
	}
	if header[0] != ChannelAuth {
		log.Printf("⚠️  [Auth] Expected 0xFF, got 0x%02X from %s", header[0], c.addr)
		return false
	}
	dataLen := binary.BigEndian.Uint32(header[1:5])
	if dataLen > 1024 {
		return false
	}
	buf := make([]byte, dataLen)
	if _, err := io.ReadFull(c.conn, buf); err != nil {
		return false
	}
	if string(buf) != expected {
		log.Printf("⚠️  [Auth] Invalid token from %s", c.addr)
		return false
	}
	return true
}

// ── 收/发循环 ─────────────────────────────────────────────

func (s *RelayServer) receiveLoop(c *Client) {
	defer func() {
		if r := recover(); r != nil {
			log.Printf("❌ [Panic] receiveLoop: %v", r)
		}
	}()

	for {
		header := make([]byte, 5)
		if _, err := io.ReadFull(c.conn, header); err != nil {
			if err != io.EOF {
				label := c.addr
				if c.isBridge {
					label = fmt.Sprintf("Bridge[%s]@%s", c.bridgeName, c.addr)
				}
				log.Printf("⚠️  [Read] %s: %v", label, err)
			}
			return
		}

		channel := header[0]
		dataLen := binary.BigEndian.Uint32(header[1:5])

		if dataLen > MaxFrameSize {
			log.Printf("⚠️  [Drop] Oversized frame %d bytes from %s", dataLen, c.addr)
			return
		}

		// 长度0 = 订阅请求
		if dataLen == 0 {
			s.subscribe(c, channel, nil)
			continue
		}

		data := make([]byte, dataLen)
		if _, err := io.ReadFull(c.conn, data); err != nil {
			log.Printf("⚠️  [Read] data from %s: %v", c.addr, err)
			return
		}

		frame, err := UnmarshalFrame(header, data)
		if err != nil {
			log.Printf("⚠️  [Parse] %s: %v", c.addr, err)
			continue
		}

		s.stats.IncrementRx(channel)
		s.broadcast(frame, c)
	}
}

func (s *RelayServer) sendLoop(c *Client) {
	defer func() {
		if r := recover(); r != nil {
			log.Printf("❌ [Panic] sendLoop: %v", r)
		}
	}()
	for {
		select {
		case data := <-c.sendChan:
			if _, err := c.conn.Write(data); err != nil {
				return
			}
		case <-c.closeChan:
			return
		}
	}
}

// ── 处理入站连接 ──────────────────────────────────────────

func (s *RelayServer) HandleClient(conn net.Conn, authToken string) {
	c := NewClient(conn)
	conn.SetDeadline(time.Now().Add(AuthTimeout))

	if !s.authenticate(c, authToken) {
		log.Printf("❌ [Auth Failed] %s", c.addr)
		c.Close()
		return
	}
	conn.SetDeadline(time.Time{})
	c.authenticated = true
	log.Printf("✅ [Connect] %s", c.addr)

	s.addClient(c)
	go s.sendLoop(c)
	s.receiveLoop(c)
	s.removeClient(c)
	c.Close()
	log.Printf("❌ [Disconnect] %s", c.addr)
}

// ── 桥接（主动外连） ──────────────────────────────────────

func (s *RelayServer) RunBridge(mode string, task RemoteTask) {
	logPrefix := fmt.Sprintf("[%s-%s]", mode, task.Url)
	for {
		log.Printf("%s 连接中...", logPrefix)
		addr := strings.TrimPrefix(task.Url, "tcp://")
		conn, err := net.DialTimeout("tcp", addr, 10*time.Second)
		if err != nil {
			log.Printf("❌ %s 连接失败: %v (5s 后重试)", logPrefix, err)
			time.Sleep(5 * time.Second)
			continue
		}
		if tc, ok := conn.(*net.TCPConn); ok {
			tc.SetNoDelay(true)
			tc.SetWriteBuffer(SendBufferSize)
		}
		log.Printf("✅ %s 连接成功", logPrefix)

		// 发认证帧
		authFrame := s.buildAuthFrame(task.AuthToken)
		if _, err := conn.Write(authFrame); err != nil {
			log.Printf("❌ %s 认证失败: %v", logPrefix, err)
			conn.Close()
			time.Sleep(5 * time.Second)
			continue
		}

		c := NewClient(conn)
		c.authenticated = true
		c.isBridge = true
		c.bridgeName = task.Name
		s.addClient(c)

		// 按主题映射订阅通道
		for channel, topics := range s.buildChannelTopicMap(task.Topics) {
			conn.Write(s.buildSubscribeFrame(channel))
			s.subscribe(c, channel, topics)
		}
		log.Printf("🔗 %s 就绪 | Mode: %s", logPrefix, mode)

		go s.sendLoop(c)
		s.receiveLoop(c)
		s.removeClient(c)
		c.Close()
		log.Printf("⚠️ %s 断开，5s 后重连...", logPrefix)
		time.Sleep(5 * time.Second)
	}
}

func (s *RelayServer) buildChannelTopicMap(topics []string) map[byte][]string {
	result := make(map[byte][]string)
	if len(topics) == 0 {
		if len(s.config.ChannelMappings) > 0 {
			for _, m := range s.config.ChannelMappings {
				result[m.ID] = []string{">"}
			}
		} else {
			for _, ch := range []byte{ChannelVideo, ChannelAudio, ChannelCmd, ChannelResult} {
				result[ch] = []string{">"}
			}
		}
		return result
	}

	defaultMap := map[string]byte{
		"video": ChannelVideo, "cam": ChannelVideo,
		"audio": ChannelAudio, "mic": ChannelAudio,
		"cmd": ChannelCmd, "control": ChannelCmd,
		"result": ChannelResult, "response": ChannelResult,
	}

	for _, topic := range topics {
		matched := false
		if len(s.config.ChannelMappings) > 0 {
			for _, m := range s.config.ChannelMappings {
				for _, pfx := range m.TopicPrefix {
					if strings.HasPrefix(topic, pfx) {
						result[m.ID] = append(result[m.ID], topic)
						matched = true
						break
					}
				}
				if matched {
					break
				}
			}
		} else {
			for pfx, ch := range defaultMap {
				if strings.HasPrefix(topic, pfx) {
					result[ch] = append(result[ch], topic)
					matched = true
					break
				}
			}
		}
		if !matched {
			log.Printf("⚠️  [Bridge] Topic '%s' 未匹配，使用默认通道 0x01", topic)
			result[ChannelVideo] = append(result[ChannelVideo], topic)
		}
	}
	return result
}

func (s *RelayServer) buildAuthFrame(token string) []byte {
	b := []byte(token)
	frame := make([]byte, 5+len(b))
	frame[0] = ChannelAuth
	binary.BigEndian.PutUint32(frame[1:5], uint32(len(b)))
	copy(frame[5:], b)
	return frame
}

func (s *RelayServer) buildSubscribeFrame(channel byte) []byte {
	frame := make([]byte, 5)
	frame[0] = channel
	return frame
}

// ── 启动 ──────────────────────────────────────────────────

func (s *RelayServer) Run() error {
	for _, srv := range s.config.LocalServers {
		go s.startLocalServer(srv)
	}
	for _, task := range s.config.RemotePulls {
		go s.RunBridge("Pull", task)
	}
	for _, task := range s.config.RemotePushs {
		go s.RunBridge("Push", task)
	}
	go func() {
		ticker := time.NewTicker(30 * time.Second)
		defer ticker.Stop()
		for range ticker.C {
			s.stats.Report()
		}
	}()
	select {}
}

func (s *RelayServer) startLocalServer(srv LocalServer) {
	addr := fmt.Sprintf("0.0.0.0:%d", srv.Port)
	ln, err := net.Listen("tcp", addr)
	if err != nil {
		log.Fatalf("❌ [Port %d] 启动失败: %v", srv.Port, err)
	}
	defer ln.Close()

	jsStatus := "OFF"
	if srv.EnableJS {
		jsStatus = fmt.Sprintf("ON (%dMB)", srv.JSMaxMem/1024/1024)
	}
	log.Printf("✅ [Server] %s port:%d JS:%s", srv.Name, srv.Port, jsStatus)

	for {
		conn, err := ln.Accept()
		if err != nil {
			log.Printf("❌ [Accept] %v", err)
			continue
		}
		if tc, ok := conn.(*net.TCPConn); ok {
			tc.SetNoDelay(true)
			tc.SetWriteBuffer(SendBufferSize)
		}
		go s.HandleClient(conn, srv.AuthToken)
	}
}
