// healthcheck-server: a minimal server for the COLL demo firmware.
//
// It announces itself on the local network as an mDNS service, so the ESP32
// finds it without knowing this machine's address, and logs every healthcheck
// the ESP32 posts to /health. Standard library only.
package main

import (
	"context"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"log"
	"net"
	"net/http"
	"os"
	"os/exec"
	"os/signal"
	"runtime"
	"strconv"
	"sync"
	"syscall"
	"time"
)

const (
	serviceType = "_powermeter-demo._tcp" // must match APP_DEMO_SERVICE_TYPE in app_config.h
	silentAfter = 15 * time.Second
)

// announce registers the mDNS service with the operating system's own
// responder, by running its command-line tool for as long as ctx lives:
// dns-sd on macOS (built in), avahi-publish-service on Linux (avahi-utils).
func announce(ctx context.Context, name string, port int) error {
	var cmd *exec.Cmd
	switch runtime.GOOS {
	case "darwin":
		cmd = exec.CommandContext(ctx, "dns-sd", "-R", name, serviceType, "local.", strconv.Itoa(port))
	case "linux":
		cmd = exec.CommandContext(ctx, "avahi-publish-service", name, serviceType, strconv.Itoa(port))
	default:
		return fmt.Errorf("no mDNS announcer known for %s: set DEMO_SERVER_URL in .env instead", runtime.GOOS)
	}
	if err := cmd.Start(); err != nil {
		return err
	}
	go func() {
		if err := cmd.Wait(); err != nil && ctx.Err() == nil {
			log.Printf("WARN  the mDNS announcement stopped: %v", err)
		}
	}()
	return nil
}

// Healthcheck is what the firmware posts to /health.
type Healthcheck struct {
	Device  string  `json:"device"`
	MAC     string  `json:"mac"`
	IP      string  `json:"ip"`
	SSID    string  `json:"ssid"`
	RSSI    int     `json:"rssi"`
	UptimeS int64   `json:"uptime_s"`
	PowerW  float64 `json:"power_w"`
}

type deviceState struct {
	Last     Healthcheck `json:"last"`
	LastSeen time.Time   `json:"last_seen"`
	Silent   bool        `json:"silent"`
}

type server struct {
	mu      sync.Mutex
	devices map[string]*deviceState // by MAC
}

func (s *server) handleHealth(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "use POST", http.StatusMethodNotAllowed)
		return
	}
	var hc Healthcheck
	if err := json.NewDecoder(http.MaxBytesReader(w, r.Body, 4096)).Decode(&hc); err != nil {
		http.Error(w, "invalid JSON", http.StatusBadRequest)
		return
	}
	key := hc.MAC
	if key == "" {
		key = r.RemoteAddr
	}

	s.mu.Lock()
	state, known := s.devices[key]
	if !known {
		state = &deviceState{}
		s.devices[key] = state
	}
	wasSilent := state.Silent
	state.Last, state.LastSeen, state.Silent = hc, time.Now(), false
	s.mu.Unlock()

	switch {
	case !known:
		log.Printf("NEW   %s (%s) connected", hc.Device, key)
	case wasSilent:
		log.Printf("BACK  %s (%s) is reporting again", hc.Device, key)
	}
	log.Printf("OK    %s ip=%s wifi=%q rssi=%d dBm uptime=%ds power=%.0f W",
		hc.Device, hc.IP, hc.SSID, hc.RSSI, hc.UptimeS, hc.PowerW)

	w.Header().Set("Content-Type", "application/json")
	fmt.Fprintln(w, `{"ok":true}`)
}

func (s *server) handleStatus(w http.ResponseWriter, r *http.Request) {
	if r.URL.Path != "/" {
		http.NotFound(w, r)
		return
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	w.Header().Set("Content-Type", "application/json")
	enc := json.NewEncoder(w)
	enc.SetIndent("", "  ")
	enc.Encode(s.devices)
}

// watch logs once when a device stops reporting.
func (s *server) watch(ctx context.Context) {
	ticker := time.NewTicker(time.Second)
	defer ticker.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-ticker.C:
			s.mu.Lock()
			for key, state := range s.devices {
				if !state.Silent && time.Since(state.LastSeen) > silentAfter {
					state.Silent = true
					log.Printf("LOST  %s (%s): no healthcheck for %s", state.Last.Device, key, silentAfter)
				}
			}
			s.mu.Unlock()
		}
	}
}

func main() {
	port := flag.Int("port", 8080, "TCP port to listen on")
	flag.Parse()

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()

	srv := &server{devices: map[string]*deviceState{}}
	mux := http.NewServeMux()
	mux.HandleFunc("/health", srv.handleHealth)
	mux.HandleFunc("/", srv.handleStatus)

	listener, err := net.Listen("tcp", fmt.Sprintf(":%d", *port))
	if err != nil {
		log.Fatalf("cannot listen on port %d: %v", *port, err)
	}

	if err := announce(ctx, "powermeter-demo", *port); err != nil {
		log.Printf("WARN  cannot announce the mDNS service: %v", err)
		log.Printf("listening on port %d (not announced)", *port)
	} else {
		log.Printf("listening on port %d, announced as %s", *port, serviceType)
	}
	log.Printf("status page: http://localhost:%d/   stop with Ctrl+C", *port)

	go srv.watch(ctx)

	httpServer := &http.Server{Handler: mux, ReadHeaderTimeout: 5 * time.Second}
	go func() {
		<-ctx.Done()
		shutdownCtx, cancel := context.WithTimeout(context.Background(), 2*time.Second)
		defer cancel()
		httpServer.Shutdown(shutdownCtx)
	}()
	if err := httpServer.Serve(listener); err != nil && !errors.Is(err, http.ErrServerClosed) {
		log.Fatal(err)
	}
	log.Print("stopped")
}
