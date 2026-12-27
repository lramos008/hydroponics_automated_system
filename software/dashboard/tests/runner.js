// Mini framework de tests para el navegador, sin dependencias.
(function (g) {
  'use strict';
  var tests = [];
  g.test = function (name, fn) { tests.push({ name: name, fn: fn }); };
  g.assert = function (cond, msg) { if (!cond) throw new Error(msg || 'aserción falsa'); };
  g.equal = function (actual, expected, msg) {
    var a = JSON.stringify(actual), e = JSON.stringify(expected);
    if (a !== e) throw new Error((msg ? msg + ': ' : '') + 'se esperaba ' + e + ' y dio ' + a);
  };

  g.runTests = async function () {
    var list = document.getElementById('results');
    var failed = [];
    for (var t of tests) {
      var li = document.createElement('li');
      try { await t.fn(); li.textContent = 'OK   ' + t.name; }
      catch (e) {
        li.textContent = 'FALLA ' + t.name + ' — ' + e.message;
        li.style.color = '#a3261b';
        failed.push(t.name + ': ' + e.message);
      }
      list.appendChild(li);
    }
    var summary = (tests.length - failed.length) + ' de ' + tests.length + ' tests OK';
    document.getElementById('summary').textContent = summary;
    document.title = summary;
    g.testResults = { total: tests.length, failed: failed };
  };
})(globalThis);
