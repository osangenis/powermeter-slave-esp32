// simulator: stands in for one of the two ESP32 roles, to test the other one
// with a single board. Standard library only.
//
//	-mode sec   acts as SEC: announces the mDNS service COLL looks for and
//	            prints every reading COLL posts to /reading.
//	-mode coll  acts as COLL: posts a random demo reading to SEC every 2 s.
//
// The protocol is the one in components/power_link (power_link.h).
package main

import (
	"bytes"
	"context"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"io"
	"log"
	"math/rand"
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
	serviceType   = "_powermeter-sec._tcp"                // APP_LINK_SERVICE_TYPE + APP_LINK_SERVICE_PROTO in app_config.h
	readingPath   = "/reading"                            // POWER_LINK_PATH in power_link.h
	defaultSecURL = "http://powermeter-sec.local/reading" // APP_LINK_HOSTNAME, APP_LINK_PORT in app_config.h
	contractW     = 4600.0                                // APP_CONTRACT_POWER_W in app_config.h
	sendEvery     = 2 * time.Second
	silentAfter   = 10 * time.Second // APP_LINK_STALE_MS in app_config.h
)

// Reading is the JSON body COLL posts to SEC.
type Reading struct {
	Seq       uint32  `json:"seq"`
	UptimeMs  int64   `json:"uptime_ms"`
	PowerW    float64 `json:"power_w"`
	VoltageV  float64 `json:"voltage_v"`
	CurrentA  float64 `json:"current_a"`
	EnergyKWh float64 `json:"energy_kwh"`
	Demo      bool    `json:"demo"`
}

// ---------------------------------------------------------------- SEC mode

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
		return fmt.Errorf("no mDNS announcer known for %s: set SEC_URL in .env instead", runtime.GOOS)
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

type secServer struct {
	mu       sync.Mutex
	lastSeen time.Time
	silent   bool
}

func (s *secServer) handleReading(w http.ResponseWriter, r *http.Request) {
	if r.Method != http.MethodPost {
		http.Error(w, "use POST", http.StatusMethodNotAllowed)
		return
	}
	var reading Reading
	if err := json.NewDecoder(http.MaxBytesReader(w, r.Body, 4096)).Decode(&reading); err != nil {
		http.Error(w, "invalid JSON", http.StatusBadRequest)
		return
	}

	s.mu.Lock()
	first, wasSilent := s.lastSeen.IsZero(), s.silent
	s.lastSeen, s.silent = time.Now(), false
	s.mu.Unlock()

	host, _, _ := net.SplitHostPort(r.RemoteAddr)
	switch {
	case first:
		log.Printf("NEW   COLL at %s is sending readings", host)
	case wasSilent:
		log.Printf("BACK  COLL at %s is sending again", host)
	}
	demo := ""
	if reading.Demo {
		demo = " (demo)"
	}
	log.Printf("READ  #%d %.0f W (%d%% of contract)  %.0f V  %.1f A  %.1f kWh%s",
		reading.Seq, reading.PowerW, int(reading.PowerW*100/contractW+0.5),
		reading.VoltageV, reading.CurrentA, reading.EnergyKWh, demo)

	w.Header().Set("Content-Type", "application/json")
	fmt.Fprintln(w, `{"ok":true}`)
}

// watch logs once when COLL stops sending.
func (s *secServer) watch(ctx context.Context) {
	ticker := time.NewTicker(time.Second)
	defer ticker.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-ticker.C:
			s.mu.Lock()
			if !s.lastSeen.IsZero() && !s.silent && time.Since(s.lastSeen) > silentAfter {
				s.silent = true
				log.Printf("LOST  no reading from COLL for %s", silentAfter)
			}
			s.mu.Unlock()
		}
	}
}

func runSec(ctx context.Context, port int) {
	srv := &secServer{}
	mux := http.NewServeMux()
	mux.HandleFunc(readingPath, srv.handleReading)

	listener, err := net.Listen("tcp", fmt.Sprintf(":%d", port))
	if err != nil {
		log.Fatalf("cannot listen on port %d: %v", port, err)
	}
	if err := announce(ctx, "Powermeter SEC simulator", port); err != nil {
		log.Printf("WARN  cannot announce the mDNS service: %v", err)
		log.Printf("simulating SEC on port %d (not announced)", port)
	} else {
		log.Printf("simulating SEC on port %d, announced as %s", port, serviceType)
	}
	log.Print("waiting for readings from COLL; stop with Ctrl+C")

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
}

// --------------------------------------------------------------- COLL mode

// randomReading mimics the demo firmware: 0 to 125 % of the contracted power.
func randomReading(seq uint32, started time.Time) Reading {
	power := rand.Float64() * contractW * 1.25
	voltage := 225 + rand.Float64()*10
	return Reading{
		Seq:       seq,
		UptimeMs:  time.Since(started).Milliseconds(),
		PowerW:    float64(int(power)),
		VoltageV:  float64(int(voltage*10)) / 10,
		CurrentA:  float64(int(power/voltage*100)) / 100,
		EnergyKWh: 1234.5 + float64(seq)*0.01,
		Demo:      true,
	}
}

func post(client *http.Client, url string, reading Reading) error {
	body, _ := json.Marshal(reading)
	resp, err := client.Post(url, "application/json", bytes.NewReader(body))
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	io.Copy(io.Discard, resp.Body)
	if resp.StatusCode != http.StatusOK {
		return fmt.Errorf("SEC answered %s", resp.Status)
	}
	return nil
}

func runColl(ctx context.Context, url string) {
	log.Printf("simulating COLL: a random reading every %s to %s; stop with Ctrl+C", sendEvery, url)
	client := &http.Client{Timeout: 3 * time.Second}
	started := time.Now()
	ticker := time.NewTicker(sendEvery)
	defer ticker.Stop()
	for seq := uint32(1); ; seq++ {
		reading := randomReading(seq, started)
		if err := post(client, url, reading); err != nil {
			log.Printf("FAIL  #%d not delivered: %v", seq, err)
		} else {
			log.Printf("SENT  #%d %.0f W (%d%% of contract)", seq, reading.PowerW, int(reading.PowerW*100/contractW+0.5))
		}
		select {
		case <-ctx.Done():
			return
		case <-ticker.C:
		}
	}
}

func main() {
	mode := flag.String("mode", "", "role to simulate: sec or coll")
	port := flag.Int("port", 8080, "sec mode: TCP port to listen on")
	url := flag.String("url", defaultSecURL, "coll mode: where SEC receives readings")
	flag.Parse()

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()

	switch *mode {
	case "sec":
		runSec(ctx, *port)
	case "coll":
		runColl(ctx, *url)
	default:
		fmt.Fprintln(os.Stderr, "usage: simulator -mode sec [-port 8080] | -mode coll [-url http://.../reading]")
		os.Exit(2)
	}
	log.Print("stopped")
}
