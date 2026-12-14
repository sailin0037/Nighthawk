import './style.css';
import './backgrounds.css';

document.addEventListener('DOMContentLoaded', () => {
  const canvas = document.querySelector('#webgl-canvas');
  if (canvas) {
    import('./ShaderBackground.js').then(({ ShaderBackground }) => {
      new ShaderBackground(canvas);
    });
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

    requestAnimationFrame(() => {
      revealElements.forEach(element => observer.observe(element));
    });
  }
});
