package com.skynet.codegenerator.cpp;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.skynet.codegenerator.GenerateContext;
import com.skynet.codegenerator.meta.BaseDomainManager;
import com.skynet.codegenerator.meta.Domain;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** Invoke each real implementation in its own classpath with identical inputs. */
class CheckerPresentationMetadataProbe {
    private static final List<String> LOCALES = List.of(
        "en", "zh-CN", "zh-TW", "ja", "ko", "de", "fr", "es", "pt", "ar", "th", "id", "fil", "uk", "vi");

    private static Domain domain(byte[] input, String scope) {
        GenerateContext context = new GenerateContext(scope, "model.xml");
        context.setEntranceFile("model.xml");
        context.appendFile("model.xml", input);
        BaseDomainManager manager = new BaseDomainManager();
        return manager.getDomain(manager.parse(context));
    }

    private static void labels(Domain domain) {
        for (var entity : domain.getObjectDescriptors()) {
            for (String locale : LOCALES) {
                String key = locale.replace('-', '_');
                entity.setAttributes("message_label_" + key,
                    entity.getName() + " label " + locale + " \"quote\" \\ # 😀\u202e\n");
                for (var field : entity.getFields()) {
                    field.setAttributes("message_label_" + key,
                        field.getName() + " label " + locale + " \"quote\" \\ # 😀\u202e\n");
                    field.setAttributes("message_classifier_" + key, "unit " + locale + "\u202e");
                }
            }
        }
    }

    private static Object invoke(Method method, Object... args) throws Exception {
        try {
            return method.invoke(null, args);
        } catch (InvocationTargetException error) {
            Throwable cause = error.getCause();
            Map<String, String> rejected = new LinkedHashMap<>();
            rejected.put("errorType", cause.getClass().getName());
            rejected.put("message", cause.getMessage());
            return rejected;
        }
    }

    public static void main(String[] args) throws Exception {
        if (args.length != 2 || !List.of("original", "candidate").contains(args[1])) {
            throw new IllegalArgumentException("Require a model path and explicit implementation role");
        }
        boolean original = args[1].equals("original");
        byte[] input = Files.readAllBytes(Path.of(args[0]));
        String scope = original ? "rust-lib-core" : "cpp-lib-core";
        Class<?> implementation = Class.forName(original
            ? "com.skynet.codegenerator.checker.CheckerPresentationGeneration"
            : "com.skynet.codegenerator.cpp.CppCheckerPresentationMetadata");
        Method json = implementation.getDeclaredMethod("json", Domain.class, String.class);
        json.setAccessible(true);
        Class<?> target = original ? Class.forName("com.skynet.codegenerator.meta.CheckerMessageRuntimeTarget") : implementation;
        Method supports = original ? target.getDeclaredMethod("supports", Domain.class, String.class)
            : target.getDeclaredMethod("enabled", Domain.class);
        supports.setAccessible(true);
        List<Object> records = new ArrayList<>();
        Domain plain = domain(input, scope);
        records.add(invoke(json, plain, "rust"));
        Domain localized = domain(input, scope);
        labels(localized);
        records.add(invoke(json, localized, "rust"));
        Domain collision = domain(input, scope);
        var selected = collision.getObjectDescriptors().stream()
            .filter(entity -> entity.getFields().size() > 1).findFirst().orElseThrow();
        selected.getFields().get(1).setName(selected.getFields().get(0).getName());
        records.add(invoke(json, collision, "rust"));
        Domain version = domain(input, scope);
        records.add(original ? invoke(supports, version, "rust") : invoke(supports, version));
        for (String value : List.of("7.0.0", "7.1", "7.1.0-dev.0", "=v8.2.0", "8.2.0",
                                   ">=99.0", "*", "999999999999999999999.1.0", " ")) {
            version.setAttributes("teaql_rs_version", value);
            records.add(original ? invoke(supports, version, "rust") : invoke(supports, version));
        }
        System.out.println(new ObjectMapper().writeValueAsString(records));
    }
}
