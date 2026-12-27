// Gráfico de línea de una serie con banda objetivo, en SVG.
(function (HAS) {
  'use strict';
  var NS = 'http://www.w3.org/2000/svg';
  var W = 360, H = 130, L = 30, R = 6, T = 8, B = 8;

  // Geometría pura: escalas y puntos.
  HAS.chartGeometry = function (points, band) {
    var values = points.map(function (p) { return p.v; }).concat(band || []);
    var lo = Math.min.apply(null, values), hi = Math.max.apply(null, values);
    var pad = (hi - lo) * 0.15 || 0.5;
    lo -= pad; hi += pad;
    var t0 = points.length ? points[0].t : 0;
    var span = points.length > 1 ? points[points.length - 1].t - t0 : 0;
    var x = function (t) { return span ? L + (t - t0) / span * (W - L - R) : L; };
    var y = function (v) { return T + (hi - v) / (hi - lo) * (H - T - B); };
    return { lo: lo, hi: hi, x: x, y: y, xy: points.map(function (p) { return [x(p.t), y(p.v)]; }) };
  };

  function el(tag, attrs, parent) {
    var node = document.createElementNS(NS, tag);
    Object.keys(attrs).forEach(function (k) { node.setAttribute(k, attrs[k]); });
    if (parent) parent.appendChild(node);
    return node;
  }

  HAS.createChart = function (container, options) {
    var svg = el('svg', { viewBox: '0 0 ' + W + ' ' + H, width: '100%', role: 'img', 'aria-label': options.label }, container);
    var foot = document.createElement('div');
    foot.className = 'chart-foot';
    var from = document.createElement('span'), to = document.createElement('span');
    foot.append(from, to);
    container.appendChild(foot);
    var points = [], band = null, geo = null, hover = null;
    var fmt = function (v) { return HAS.formatNumber(v, options.decimals); };

    function draw() {
      svg.replaceChildren();
      if (!points.length) { from.textContent = 'Sin datos'; to.textContent = ''; return; }
      geo = HAS.chartGeometry(points, band);
      if (band) el('rect', { x: L, width: W - L - R, y: geo.y(band[1]), height: geo.y(band[0]) - geo.y(band[1]), fill: options.bandColor }, svg);
      (band || [geo.lo, geo.hi]).forEach(function (v) {
        el('line', { x1: L, x2: W - R, y1: geo.y(v), y2: geo.y(v), class: 'grid' }, svg);
        el('text', { x: L - 4, y: geo.y(v) + 3, 'text-anchor': 'end', class: 'tick' }, svg).textContent = fmt(v);
      });
      el('polyline', { points: geo.xy.map(function (p) { return p[0].toFixed(1) + ',' + p[1].toFixed(1); }).join(' '), fill: 'none', stroke: options.color, 'stroke-width': 2, 'stroke-linejoin': 'round' }, svg);
      var i = hover === null ? points.length - 1 : Math.min(hover, points.length - 1);
      if (hover !== null) el('line', { x1: geo.xy[i][0], x2: geo.xy[i][0], y1: T, y2: H - B, class: 'cross' }, svg);
      el('circle', { cx: geo.xy[i][0], cy: geo.xy[i][1], r: 4, fill: options.color, stroke: '#fff', 'stroke-width': 2 }, svg);
      from.textContent = HAS.formatTime(points[0].t);
      to.textContent = (hover === null ? 'ahora' : HAS.formatTime(points[i].t)) + ': ' + fmt(points[i].v);
    }

    svg.addEventListener('pointermove', function (e) {
      if (!geo || !points.length) return;
      var box = svg.getBoundingClientRect();
      var px = (e.clientX - box.left) / box.width * W;
      var best = 0;
      geo.xy.forEach(function (p, i) { if (Math.abs(p[0] - px) < Math.abs(geo.xy[best][0] - px)) best = i; });
      hover = best;
      draw();
    });
    svg.addEventListener('pointerleave', function () { hover = null; draw(); });

    return {
      update: function (newPoints, newBand) { points = newPoints; band = newBand; draw(); }
    };
  };
})(globalThis.HAS = globalThis.HAS || {});
