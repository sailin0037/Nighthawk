import './style.css';
import './backgrounds.css';

function enableDesktopBackground(canvas) {
  const motion = window.matchMedia('(min-width: 769px) and (pointer: fine) and (prefers-reduced-motion: no-preference)');
  async function loadShader() {
    if (!motion.matches) return;
    motion.removeEventListener('change', loadShader);
    try {
      const { ShaderBackground } = await import('./ShaderBackground.js');
      new ShaderBackground(canvas, motion);
    } catch {
      canvas.removeAttribute('data-rendering');
    }
  }

  motion.addEventListener('change', loadShader);
  loadShader();
}

document.addEventListener('DOMContentLoaded', () => {
  const canvas = document.querySelector('#webgl-canvas');
  if (canvas) {
    window.addEventListener('load', () => enableDesktopBackground(canvas), { once: true });
  }

  const cursor = document.querySelector('.custom-cursor');
  if (cursor) {
    document.addEventListener('pointermove', (event) => {
      cursor.style.transform = `translate(${event.clientX}px, ${event.clientY}px) translate(-50%, -50%)`;
    }, { passive: true });
  }

  const revealElements = document.querySelectorAll('.reveal');
  if (revealElements.length && 'IntersectionObserver' in window) {
    const observer = new IntersectionObserver((entries, instance) => {
      for (const entry of entries) {
        if (!entry.isIntersecting) continue;
        entry.target.classList.add('active');
        instance.unobserve(entry.target);
      }
    }, { threshold: 0.1, rootMargin: '0px 0px -50px 0px' });

    revealElements.forEach(element => observer.observe(element));
  }
});
