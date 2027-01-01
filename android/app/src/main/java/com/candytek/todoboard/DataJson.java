package com.candytek.todoboard;

import android.util.JsonReader;
import android.util.JsonToken;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.io.StringReader;

/** Strict, shallow JSON for backups and untrusted WebDAV data. */
final class DataJson {
    static JSONObject read(String text) throws JSONException {
        try (JsonReader in = new JsonReader(new StringReader(text))) {
            Object result = value(in, 0);
            Board.check(result instanceof JSONObject && in.peek() == JsonToken.END_DOCUMENT);
            return (JSONObject) result;
        } catch (IOException | NumberFormatException error) {
            throw new JSONException("Invalid document");
        }
    }

    private static Object value(JsonReader in, int depth) throws IOException, JSONException {
        Board.check(depth < 12);
        switch (in.peek()) {
            case BEGIN_OBJECT:
                JSONObject object = new JSONObject();
                in.beginObject();
                while (in.hasNext()) {
                    String name = in.nextName();
                    Board.check(!object.has(name));
                    object.put(name, value(in, depth + 1));
                }
                in.endObject();
                return object;
            case BEGIN_ARRAY:
                JSONArray array = new JSONArray();
                in.beginArray();
                while (in.hasNext()) {
                    Board.check(array.length() < 100000);
                    array.put(value(in, depth + 1));
                }
                in.endArray();
                return array;
            case STRING: return in.nextString();
            case BOOLEAN: return in.nextBoolean();
            case NUMBER:
                long number = Long.parseLong(in.nextString());
                if (number == (int) number) return (int) number;
                return number;
            default: throw new JSONException("Unexpected value");
        }
    }

    static String text(JSONObject object, String key) throws JSONException {
        Object field = object.get(key);
        Board.check(field instanceof String);
        return (String) field;
    }

    static boolean flag(JSONObject object, String key) throws JSONException {
        if (!object.has(key)) return false;
        Object field = object.get(key);
        Board.check(field instanceof Boolean);
        return (boolean) field;
    }

    static long rank(JSONObject object, long fallback) throws JSONException {
        if (!object.has("rank")) return fallback;
        Object field = object.get("rank");
        Board.check(field instanceof Integer || field instanceof Long);
        return ((Number) field).longValue();
    }
}
