/* POSEIDON Pages (Chart Room): Day / Night toggle and the small-screen menu. Nothing else moves. */
(function () {
  var root = document.documentElement;
  var btn = document.querySelector('.theme-btn');
  if (btn) btn.addEventListener('click', function () {
    var cur = root.dataset.theme || (matchMedia('(prefers-color-scheme: light)').matches ? 'day' : 'night');
    var next = cur === 'night' ? 'day' : 'night';
    root.dataset.theme = next;
    try { localStorage.setItem('poseidon-theme', next); } catch (e) {}
  });
  var menu = document.querySelector('.menu-btn'), nav = document.getElementById('site-nav');
  if (menu && nav) menu.addEventListener('click', function () {
    var open = nav.classList.toggle('open');
    menu.setAttribute('aria-expanded', open ? 'true' : 'false');
  });
})();
