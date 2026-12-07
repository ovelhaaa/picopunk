const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');

module.exports = function readParityFile(path, frames) {
    let data = readFileSync(path);
    if (process.platform === 'win32' && data.length > frames * 4) {
        // The archived C emitters use text stdout under MinGW. Undo only its LF expansion.
        let bytes = 0;
        for (let i = 0; i < data.length; ++i)
            if (data[i] !== 13 || data[i+1] !== 10) data[bytes++] = data[i];
        data = data.subarray(0,bytes);
    }
    assert.equal(data.length,frames*4);
    return data;
};
