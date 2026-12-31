/**
 * Names that the Closure compiler must not change
 * @externs
 */
var localStorage;
localStorage.key = function(index) {};
localStorage.getItem = function(key) {};
localStorage.setItem = function(key, value) {};
localStorage.removeItem = function(key) {};
