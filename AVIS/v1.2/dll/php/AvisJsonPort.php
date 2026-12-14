<?php

class AvisJsonPort
{
    private static $channel = null;

    public static function portToFile(array $node, string $targetAvisFile, $targetHwnd = null, array $context = array())
    {
        $envelope = array(
            'hwnd'    => self::handleToInt($targetHwnd),
            'node'    => $node,
            'context' => $context,
        );

        self::$channel = $envelope;

        $AVIS_PORTED_ENVELOPE = $envelope;
        $AVIS_CONTROL_NODE    = $node;
        $AVIS_PARENT_HWND     = $targetHwnd;

        return require $targetAvisFile;
    }

    public static function receiveFromPort($fallbackNode = null, $fallbackHwnd = null): array
    {
        if (is_array(self::$channel)) {
            $env = self::$channel;
            self::$channel = null;
            return array(
                'hwnd'    => $env['hwnd'] ?? $fallbackHwnd,
                'node'    => $env['node'] ?? $fallbackNode,
                'context' => $env['context'] ?? array(),
            );
        }

        return array(
            'hwnd'    => $fallbackHwnd,
            'node'    => $fallbackNode,
            'context' => array(),
        );
    }

    public static function handleToInt($handle): int
    {
        return is_int($handle) ? $handle : 0;
    }

    public static function intToHandle($handle)
    {
        return $handle;
    }
}
