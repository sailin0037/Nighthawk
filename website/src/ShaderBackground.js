import * as THREE from 'three';

const FRAME_INTERVAL = 1000 / 30;
const PIXEL_BUDGET = 640_000;

export class ShaderBackground {
  constructor(canvas, motion) {
    this.canvas = canvas;
    this.motion = motion;
    this.renderer = new THREE.WebGLRenderer({
      canvas,
      alpha: true,
      antialias: false,
      powerPreference: 'low-power',
    });
    this.frame = null;
    this.startedAt = performance.now();
    this.lastRender = 0;
    this.animate = this.animate.bind(this);
    this.syncAnimation = this.syncAnimation.bind(this);
    
    this.scene = new THREE.Scene();
    this.camera = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1);
    
    this.uniforms = {
      u_time: { value: 0 },
      u_resolution: { value: new THREE.Vector2() },
      u_mouse: { value: new THREE.Vector2(0.5, 0.5) },
      u_camOffset: { value: new THREE.Vector2(0.0, 0.0) }
    };

    const geometry = new THREE.PlaneGeometry(2, 2);
    
    const vertexShader = `
      varying vec2 vUv;
      void main() {
        vUv = uv;
        gl_Position = vec4(position, 1.0);
      }
    `;

    const fragmentShader = `
      uniform float u_time;
      uniform vec2 u_resolution;
      uniform vec2 u_mouse;
      uniform vec2 u_camOffset;
      varying vec2 vUv;
      
      #define PI 3.14159265359

      // 2D Random
      float random (in vec2 st) {
          return fract(sin(dot(st.xy, vec2(12.9898,78.233))) * 43758.5453123);
      }

      // 2D Noise
      float noise (in vec2 st) {
          vec2 i = floor(st);
          vec2 f = fract(st);
          float a = random(i);
          float b = random(i + vec2(1.0, 0.0));
          float c = random(i + vec2(0.0, 1.0));
          float d = random(i + vec2(1.0, 1.0));
          vec2 u = f*f*(3.0-2.0*f);
          return mix(a, b, u.x) + (c - a)* u.y * (1.0 - u.x) + (d - b) * u.x * u.y;
      }

      void main() {
        vec2 uv = gl_FragCoord.xy / u_resolution.xy;
        
        // ── 3D Camera offset — cinematic parallax depth ──
        vec2 camShift = u_camOffset * 0.04;
        
        // Shift center to the left (X = 25%) to place black hole behind the text
        vec2 st = uv - vec2(0.25, 0.5) + camShift;
        st.x *= u_resolution.x / u_resolution.y;
        
        float r = length(st);
        float a = atan(st.y, st.x);
        
        // Event Horizon Radius
        float horizon = 0.12;
        
        // Gravitational Lensing (distorts space around the black hole)
        float lens = smoothstep(horizon * 4.0, horizon, r);
        vec2 warpedSt = st * (1.0 + lens * 1.5);
        float warpedR = length(warpedSt);
        
        // ── Continuous Forward Travel Illusion (Warp Tunnel) ──
        float travelSpeed = u_time * 1.5;
        
        // Generate light streaks/nebula zooming past — RED
        float streak = noise(vec2(a * 5.0, 1.0 / (warpedR + 0.01) + travelSpeed));
        float streakGlow = smoothstep(0.4, 0.8, streak) * smoothstep(2.0, 0.0, 1.0 / (warpedR + 0.01));
        // ── RED base colors ──
        vec3 streakRed = vec3(0.5, 0.04, 0.02) * streakGlow * 1.5;
        // ── BLUE alternate colors (for mouse interaction) ──
        vec3 streakBlue = vec3(0.05, 0.15, 0.5) * streakGlow * 1.5;
        
        // ── Accretion Disk ──
        float diskSpiral = noise(vec2(a * 3.0 + u_time, warpedR * 10.0 - u_time * 2.0));
        float diskFalloff = exp(-(warpedR - horizon) * 6.0);
        vec3 diskRed = vec3(1.0, 0.15, 0.05) * diskSpiral * diskFalloff * 2.0;
        vec3 diskBlue = vec3(0.2, 0.6, 1.0) * diskSpiral * diskFalloff * 2.0;
        
        // Inner glow
        float innerGlow = exp(-(warpedR - horizon) * 10.0);
        diskRed += vec3(1.0, 0.4, 0.08) * innerGlow * 1.2;
        diskBlue += vec3(0.1, 0.4, 1.0) * innerGlow * 1.2;
        
        // Ambient space
        vec3 spaceRed = vec3(0.02, 0.005, 0.005) + vec3(0.05, 0.01, 0.01) * noise(st * 2.0 - travelSpeed * 0.1);
        vec3 spaceBlue = vec3(0.005, 0.005, 0.02) + vec3(0.01, 0.01, 0.05) * noise(st * 2.0 - travelSpeed * 0.1);
        
        // ── Mouse proximity — red → blue transition ──
        vec2 mouseUV = u_mouse;
        mouseUV.x *= u_resolution.x / u_resolution.y;
        vec2 pixelUV = uv;
        pixelUV.x *= u_resolution.x / u_resolution.y;
        float mouseDist = length(pixelUV - mouseUV);
        float mouseRadius = 0.35;
        float mouseInfl = smoothstep(mouseRadius, 0.0, mouseDist);
        mouseInfl = pow(mouseInfl, 1.5);
        
        // Blend red ↔ blue based on mouse proximity
        vec3 streakColor = mix(streakRed, streakBlue, mouseInfl);
        vec3 diskColor = mix(diskRed, diskBlue, mouseInfl);
        vec3 spaceColor = mix(spaceRed, spaceBlue, mouseInfl);
        
        // ── Event Horizon Mask ──
        float blackHole = smoothstep(horizon - 0.01, horizon + 0.03, r);
        
        // Combine layers
        vec3 finalColor = mix(vec3(0.0), spaceColor + streakColor + diskColor, blackHole);
        
        // ── Nebula clouds (also color-shifted) ──
        float nebula = noise(st * 3.0 + u_time * 0.05);
        nebula *= noise(st * 6.0 - u_time * 0.08);
        vec3 nebulaRed = vec3(0.12, 0.02, 0.03);
        vec3 nebulaBlue = vec3(0.03, 0.05, 0.15);
        finalColor += mix(nebulaRed, nebulaBlue, mouseInfl) * nebula * smoothstep(0.2, 0.6, r) * 0.8;
        
        // Outer Vignette
        float vignette = distance(uv, vec2(0.5));
        finalColor *= smoothstep(0.8, 0.3, vignette);
        
        // Add subtle film grain for cinematic feel
        float grain = random(uv + u_time) * 0.04;
        finalColor += grain;
        
        gl_FragColor = vec4(finalColor, 1.0);
      }
    `;

    const material = new THREE.ShaderMaterial({
      vertexShader,
      fragmentShader,
      uniforms: this.uniforms,
      depthWrite: false,
      depthTest: false
    });

    const mesh = new THREE.Mesh(geometry, material);
    this.scene.add(mesh);

    this.resize();
    window.addEventListener('resize', () => this.resize());
    window.addEventListener('pointermove', (event) => this.onPointerMove(event), { passive: true });
    document.addEventListener('visibilitychange', this.syncAnimation);
    motion.addEventListener('change', this.syncAnimation);
    canvas.addEventListener('webglcontextlost', this.syncAnimation);
    canvas.addEventListener('webglcontextrestored', this.syncAnimation);
    this.syncAnimation();
  }

  resize() {
    const viewportWidth = Math.max(1, this.canvas.clientWidth);
    const viewportHeight = Math.max(1, this.canvas.clientHeight);
    const scale = Math.min(1, Math.sqrt(PIXEL_BUDGET / (viewportWidth * viewportHeight)));
    const width = Math.max(1, Math.floor(viewportWidth * scale));
    const height = Math.max(1, Math.floor(viewportHeight * scale));
    this.renderer.setSize(width, height, false);
    this.uniforms.u_resolution.value.set(width, height);
  }

  onPointerMove(event) {
    this.uniforms.u_mouse.value.x = event.clientX / window.innerWidth;
    this.uniforms.u_mouse.value.y = 1.0 - (event.clientY / window.innerHeight);
  }

  syncAnimation() {
    const active = this.motion.matches && !document.hidden && !this.renderer.getContext().isContextLost();
    this.canvas.toggleAttribute('data-rendering', active);
    if (active && this.frame === null) {
      this.frame = requestAnimationFrame(this.animate);
    }
    if (!active && this.frame !== null) {
      cancelAnimationFrame(this.frame);
      this.frame = null;
    }
  }

  animate(now) {
    this.frame = requestAnimationFrame(this.animate);
    const elapsed = now - this.lastRender;
    if (elapsed < FRAME_INTERVAL) return;

    this.lastRender = now - (elapsed % FRAME_INTERVAL);
    const t = (now - this.startedAt) / 1000;
    this.uniforms.u_time.value = t;

    // ── 3D Cinematic camera drift — slow autonomous parallax ──
    // Three incommensurate frequencies create non-repeating, organic motion
    this.uniforms.u_camOffset.value.x = Math.sin(t * 0.12) * 0.8 + Math.sin(t * 0.07) * 0.3;
    this.uniforms.u_camOffset.value.y = Math.cos(t * 0.09) * 0.5 + Math.sin(t * 0.05) * 0.2;

    this.renderer.render(this.scene, this.camera);
  }
}
