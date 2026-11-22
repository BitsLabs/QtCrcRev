<?php
// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Denali contributors
//
// Anonymous usage counter. Stores two integers (calculator / reverse) in
// counter.json next to this file. Only the tool name is received here — no
// message, file, or CRC data is ever sent.

header('Content-Type: application/json');
header('Cache-Control: no-store');

// Counters begin at this value.
define('START_COUNT', 10000);

$file = __DIR__ . '/counter.json';
$lock = __DIR__ . '/counter.lock';

function load_counts($file)
{
    if (is_file($file)) {
        $data = json_decode(@file_get_contents($file), true);
        if (is_array($data)) {
            return array(
                'calculator' => isset($data['calculator']) ? (int)$data['calculator'] : START_COUNT,
                'reverse'    => isset($data['reverse'])    ? (int)$data['reverse']    : START_COUNT,
            );
        }
    }
    return array('calculator' => START_COUNT, 'reverse' => START_COUNT);
}

$action = isset($_GET['action']) ? $_GET['action'] : 'read';
$tool   = isset($_GET['tool'])   ? $_GET['tool']   : '';

if ($action === 'increment' && ($tool === 'calculator' || $tool === 'reverse')) {
    $fp = fopen($lock, 'c');
    if ($fp && flock($fp, LOCK_EX)) {
        $counts = load_counts($file);
        $counts[$tool]++;
        file_put_contents($file, json_encode($counts), LOCK_EX);
        flock($fp, LOCK_UN);
        fclose($fp);
        echo json_encode($counts);
        exit;
    }
    http_response_code(500);
    echo json_encode(array('error' => 'lock failed'));
    exit;
}

echo json_encode(load_counts($file));
